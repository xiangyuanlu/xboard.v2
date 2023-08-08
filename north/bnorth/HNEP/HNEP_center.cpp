#include "HNEP_center.h"

#include <unistd.h>

#include "HNEP_define.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"
#include "resource/resource_define.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

using namespace hnep;

//初始化平台、加载配置文件和必须的初始化，以提供平台服务
// PS:只做一次性的初始化，原则上不应该开启任何线程
int HNEPCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;

  if (!InitConfig()) return CONFIG_FILE_NOT_FOUND;
  auto indexPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.indexConfig;
  // if (!ResourceMgr::GetInstance()->Init(indexPath) || !m_indexer.Load()) {
  //   Error("bnorth: resource index config failed, source file:{}", indexPath);
  //   return CONFIG_ERROR;
  // }
  if (!ResourceMgr::GetInstance()->Init(indexPath)) {
    Error("bnorth: resource index config failed, source file:{}", indexPath);
    return CONFIG_ERROR;
  }
  m_clientMgr =
      std::make_shared<HNEPClientCenter>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome, &m_cfg->alarmConf);
  m_server = std::make_unique<HNEPServer>(m_cfg->commonConf.serverConf.processThreadNum,
                                          m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName);
  return SUCCESS_X;
}

//更新北向配置和系统启动时均会调用
int HNEPCenter::UpdateOption(const XnorthOption& option) {
  Info("bnorth: UpdateOption:\n{}", option.DebugString());
  auto clientPtr = m_clientMgr->GetClient(option.id());
//先检查TF卡
#ifndef __x86_64
  if (!clientPtr && "RBC02-PRO" != m_cfg->localInfoConf.hardwareModel && bnorth_util::GetTFCard().empty()) {
    Error("Add bnorth error: neither RBC02-PRO or TF card available!");
    return NORTH_UPD_NO_TF_CARD_ERROR;
  }
#endif
  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("bnorth: parse option error:{}", e.what());
    return PARAMS_ERROR;
  };

  auto FSU_wsdlNameIt = optionJson.find(HNEPDefine::FSU_WSDL);
  //检查是否重复创建
  if (FSU_wsdlNameIt != optionJson.end() && clientPtr) {
    //只有在创建时上传SU WSDL文件，如果文件名存在且客户端也存在，则认为冲突
    Error("bnorth: confilct id: ", option.id());
    return NORTH_ALREAD_EXIST;
  }
  auto SC_wsdlNameIt = optionJson.find(HNEPDefine::SC_WSDL);
  auto initMapNameIt = optionJson.find(HNEPDefine::INIT_MAP);
  //在前端页面重复提交时检查文件：如果文件名提示更新了文件，则检查相应文件是否存在
  if (((FSU_wsdlNameIt != optionJson.end()) && (*FSU_wsdlNameIt != m_cfg->commonConf.serverConf.SUwsdlName))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *FSU_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: FSU wsdl file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }
  if (((SC_wsdlNameIt != optionJson.end()) && (*SC_wsdlNameIt != m_cfg->commonConf.clientConf.SCwsdlName))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *SC_wsdlNameIt) return CONFIG_FILE_NOT_FOUND;
    // SC WSDL文件,此时再放到对应客户端目录下,防止ID冲突前移动导致文件丢失
    auto path = m_cfg->commonConf.BNorthHome + "temp/" + m_cfg->commonConf.clientConf.SCwsdlName;
    if (access(path.c_str(), F_OK) == F_OK) {
      std::string targetDir = m_cfg->commonConf.BNorthHome + option.id() + "/";
      std::string cmd = "mkdir -p " + targetDir + ";mv " + path + " " + targetDir;
      if (0 != system(cmd.c_str())) {
        Error("bnorth: execute command {} to mv SC wsdl file error", cmd);
        return CONFIG_ERROR;
      }
    }
  }
  if (((initMapNameIt != optionJson.end()) && (*initMapNameIt != m_cfg->commonConf.fileConf.initMap))) {
    if (HNEPDefine::DEFAULT_FILE_NAME == *initMapNameIt) return CONFIG_FILE_NOT_FOUND;
    auto path = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
    if (access(path.c_str(), F_OK) != F_OK) {
      Error("bnorth: config mapper file should be uploaded but {} not found", path);
      return CONFIG_FILE_NOT_FOUND;
    }
  }

  InitResource();

  if (!UpdateGlobalOption(optionJson)) return CONFIG_ERROR;
  if (!m_server->UpdateOption(optionJson)) return CONFIG_ERROR;
  // m_storageMgr->UpdateSUID(m_cfg->localInfoConf.FSUID);
  optionJson["name"] = option.name();  //提供给Client客户端使用
  if (clientPtr) {
    if (!clientPtr->UpdateOption(optionJson)) return CONFIG_ERROR;
  } else {
    if (!m_clientMgr->AddClient(option.id(), optionJson)) return CONFIG_ERROR;
  }

  return StartPlatformThreads();
}

//删除北向配置
int HNEPCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) {
    Release();
  }
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int HNEPCenter::FreeNorth() {
  //只需Stop不能Release
  Stop();
  m_clientMgr->StopAlarmThread();
  return SUCCESS_X;
}

/*拓展接口,url各参数代表的功能:
export:导出文件路径
import:导入文件路径
check:校验,如果是在连接信息页面上传,需要立即应用
dynamicOption:北向APP获取插件的动态参数,并将配置写回
linkSchema:连接信息样式
commandSchema:指令列表样式
debug:调试连接发包
debugConfig:调试连接配置
loadFile:北向APP在保存配置前通知插件更新文件,并将配置写回
getCommandArgs:获取指令参数,在指令列表和调试时使用
setCommandArgs:设置指令参数
*/
int HNEPCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                                std::string& result) {
  if (url == "export") {
    //导出文件
    //可自定义配置的参数su.wsdl,sc.wsdl,config.csv
    result = m_cfg->commonConf.BNorthHome + params;
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    //上传文件
    result = m_cfg->commonConf.BNorthHome + "temp/" + params;
    return SUCCESS_X;
  } else if (url == "check") {
    //只检查映射表
    if (params == m_cfg->commonConf.fileConf.initMap) {
      if (!ResourceMgr::GetInstance()->CheckCSVResource(
              m_cfg->commonConf.BNorthHome + "temp/" + m_cfg->commonConf.fileConf.initMap, result))
        return FORMAT_ERROR;
    }
    return SUCCESS_X;
  } else if (url == "dynamicOption") {
    //动态渲染(连接信息)参数,只需要知道成功还是失败即可
    return SetDynamicOption(option, result) ? SUCCESS_X : UNKNOW_ERROR;
  } else if (url == "dynamicDefault") {
    if (!m_runFlag) return UNKNOW_ERROR;
    //动态默认参数,只需要知道成功还是失败即可
    nlohmann::json optionJson;
    if (GetGlobalOption(optionJson)) {
      result = optionJson.dump();
      return SUCCESS_X;
    }
    return UNKNOW_ERROR;
  } else if (url == "linkSchema") {
    return GetCfgFileContent(m_cfg->commonConf.fileConf.linkSchema, result);
  } else if (url == "commandSchema") {
    return GetCfgFileContent(m_cfg->commonConf.fileConf.commandSchema, result);
  } else if (url == "debug") {
    if (option.id().empty()) return PARAMS_ERROR;
    auto clientPtr = m_clientMgr->GetClient(option.id());
    if (!clientPtr) return PARAMS_ERROR;
    if (clientPtr->CommandLog(params, result))
      AdvancedSuccess(result);
    else
      AdvancedError(result);
    return SUCCESS_X;
  } else if (url == "debugConfig") {
    GetDebugConfig(result);
    return SUCCESS_X;
  } else if (url == "loadFile") {
    return CheckUploadedFile(option, result) ? SUCCESS_X : UNKNOW_ERROR;
  } else if (url == "getCommandArgs") {
    if (option.id().empty()) return PARAMS_ERROR;
    //每个客户端可以保存不同的指令参数
    //如果该客户端还没有自定义的指令参数,使用公共默认参数
    auto fileName = params + ".args";
    if (GetCfgFileContent(option.id() + "/" + fileName, result) != SUCCESS_X)
      return GetCfgFileContent(m_cfg->commonConf.fileConf.defaultCmdArgs + fileName, result);
    return SUCCESS_X;
  } else if (url == "setCommandArgs") {
    //设置指令参数,直接将string写入文件
    if (option.id().empty()) return PARAMS_ERROR;
    auto dirPath = m_cfg->commonConf.BNorthHome + option.id();
    return SetCommandArg(dirPath, params);
  } else if (url == "columnSchema") {
    //列表页配置
    return GetCfgFileContent(m_cfg->commonConf.fileConf.columnSchema, result);
  } else if (url == "clientList") {
    GetClientOptions(result);
    return SUCCESS_X;
  }
  return UNKNOW_ERROR;
}

bool HNEPCenter::Control(const std::string& resourceID, const std::string& sValue, std::string& errResult) {
  auto res = BCenter::Control(resourceID, sValue);
  if (res == SUCCESS_X) return true;
  // errResult = res == PARAMS_ERROR ? EnmuFailure::CTRL_PARA_ERROR : EnmuFailure::OTHER_ERROR;
  return false;
}

void HNEPCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  if (eventInfo->state.status == Status::Born) {
    m_alarmMgr->AddActiveAlarm(*eventInfo);
  } else if (eventInfo->state.status == Status::Recover) {
    m_alarmMgr->DelActiveAlarm(*eventInfo);
  }
  // auto alarmInfo = EventInfo2TAlarmInfo(*eventInfo);
  // if (nullptr == alarmInfo) {
  //   Error("bnorth: unresolvable event ruleID:{}, skip to upload", eventInfo->ruleId);
  //   return;
  // }
  // m_clientMgr->DispatchAlarm(alarmInfo);
}

bool HNEPCenter::InitConfig() {
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/HNEPBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/HNEPBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != F_OK) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return false;
  }
  //应用配置
  m_cfg = std::make_unique<HNEPConf>();
  m_cfg->serverOption = std::make_shared<SoapServerOption>();
  xpack102::json::decode_file(cfgFilePath, *m_cfg);
  //创建临时目录
  std::string cmd = "mkdir -p " + m_cfg->commonConf.BNorthHome + "temp";
  system(cmd.c_str());
  m_cfg->localInfoConf.FSUMAC = "待获取MAC地址";
  m_cfg->localInfoConf.FSUVER = util::GetAU02Version();
  return true;
}

//初始化资源
//初始化耗时操作
//在服务真正被启用时调用，以开启业务
void HNEPCenter::InitResource() {
  if (initialized) return;
  m_server->Init(m_cfg->serverOption);

  // auto storagePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.dbConfig;
  // auto fileParamPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.fileConfig;
  // m_storageMgr = std::make_shared<HNEPStorageMgr>(storagePath, fileParamPath, m_cfg->localInfoConf.FSUID);
  // m_storageMgr->Init();

  m_alarmMgr = std::make_shared<BAlarmMgr>();
  m_alarmMgr->Init();
  SetCallBack();

  // auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
  // ResourceMgr::GetInstance()->LoadCSVResource(initMapPath);

  // auto stdOptionFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  // StdOptionMgr::GetInstance().LoadStdFile(stdOptionFile);

  auto ftpCfgPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.ftpConfig;
  m_ftpServerMgr = std::make_shared<BFtpServerMgr>(ftpCfgPath);
  m_ftpServerMgr->Init();

  initialized = true;
}

bool HNEPCenter::Stop() {
  m_server->Stop();
  // m_storageMgr->Clear();
  m_alarmMgr->Clear();
  m_ftpServerMgr->Clear();
  //客户端最好放在最后一个清理
  m_clientMgr->Clear();

  StopPlatformThreads();

  return true;
}

//所有北向被删除时,释放资源,不再使用
int HNEPCenter::Release() {
  Stop();
  ResourceMgr::GetInstance()->Release(m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap);
  m_cfg->serverOption->inputTemplate.clear();
  m_cfg->serverOption->outputTemplate.clear();
  std::string suWsdlPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName;
  unlink(suWsdlPath.c_str());
  Info("bnorth: all resource release!");
  return SUCCESS_X;
}

//更新全局信息,有冲突或失败时返回false
bool HNEPCenter::UpdateGlobalOption(const nlohmann::json& optionJson) {
  m_cfg->localInfoConf.FSUID = optionJson[HNEPDefine::FSU_ID];
  m_cfg->localInfoConf.FSUIP = optionJson[HNEPDefine::FSU_IP];
  m_cfg->localInfoConf.SiteID = optionJson[HNEPDefine::SITE_ID];
  m_cfg->localInfoConf.SiteName = optionJson[HNEPDefine::SITE_NAME];
  m_cfg->localInfoConf.RoomID = optionJson[HNEPDefine::ROOM_ID];
  m_cfg->localInfoConf.RoomName = optionJson[HNEPDefine::ROOM_NAME];
  return true;
}

//有更新就返回true
// SU信息,每个AU02都不一样,但同一个B接口的所有连接都是相同的
//用于动态渲染参数
bool HNEPCenter::GetFixedOption(nlohmann::json& optionJson) {
  auto FSU_VERSIONIt = optionJson.find(HNEPDefine::FSU_VERSION);
  auto FSU_MACIt = optionJson.find(HNEPDefine::FSU_MAC);

  if (FSU_VERSIONIt == optionJson.end() || FSU_MACIt == optionJson.end() ||
      std::string(*FSU_VERSIONIt) != m_cfg->localInfoConf.FSUVER ||
      std::string(*FSU_MACIt) != m_cfg->localInfoConf.FSUMAC) {
    optionJson[HNEPDefine::FSU_VERSION] = m_cfg->localInfoConf.FSUVER;
    optionJson[HNEPDefine::FSU_MAC] = m_cfg->localInfoConf.FSUMAC;
    return true;
  }
  return false;
}

//有更新就返回true
//虽然每个连接都可以独立配置,但实际上是全局配置的信息
//用于动态渲染参数和默认参数
bool HNEPCenter::GetGlobalOption(nlohmann::json& optionJson) {
  auto FSU_IDIt = optionJson.find(HNEPDefine::FSU_ID);
  auto FSU_IPIt = optionJson.find(HNEPDefine::FSU_IP);
  auto FSU_PORTIt = optionJson.find(HNEPDefine::FSU_PORT);
  auto FSU_ADDRESSIt = optionJson.find(HNEPDefine::FSU_ADDRESS);

  auto SITE_IDIt = optionJson.find(HNEPDefine::SITE_ID);
  auto SITE_NAMEIt = optionJson.find(HNEPDefine::SITE_NAME);
  auto ROOM_IDIt = optionJson.find(HNEPDefine::ROOM_ID);
  auto ROOM_NAMEIt = optionJson.find(HNEPDefine::ROOM_NAME);

  if (FSU_IDIt == optionJson.end() || FSU_IPIt == optionJson.end() || FSU_PORTIt == optionJson.end() ||
      FSU_ADDRESSIt == optionJson.end() || SITE_IDIt == optionJson.end() || SITE_NAMEIt == optionJson.end() ||
      ROOM_IDIt == optionJson.end() || ROOM_NAMEIt == optionJson.end() ||
      std::string(*FSU_IDIt) != m_cfg->localInfoConf.FSUID || std::string(*FSU_IPIt) != m_cfg->localInfoConf.FSUIP ||
      std::string(*FSU_PORTIt) != m_cfg->serverOption->port ||
      std::string(*FSU_ADDRESSIt) != m_cfg->serverOption->address ||
      std::string(*SITE_IDIt) != m_cfg->localInfoConf.SiteID ||
      std::string(*SITE_NAMEIt) != m_cfg->localInfoConf.SiteName ||
      std::string(*ROOM_IDIt) != m_cfg->localInfoConf.RoomID ||
      std::string(*ROOM_NAMEIt) != m_cfg->localInfoConf.RoomName) {
    optionJson[HNEPDefine::FSU_ID] = m_cfg->localInfoConf.FSUID;
    optionJson[HNEPDefine::FSU_IP] = m_cfg->localInfoConf.FSUIP;
    optionJson[HNEPDefine::FSU_PORT] = m_cfg->serverOption->port;
    optionJson[HNEPDefine::FSU_ADDRESS] = m_cfg->serverOption->address;
    optionJson[HNEPDefine::SITE_ID] = m_cfg->localInfoConf.SiteID;
    optionJson[HNEPDefine::SITE_NAME] = m_cfg->localInfoConf.SiteName;
    optionJson[HNEPDefine::ROOM_ID] = m_cfg->localInfoConf.RoomID;
    optionJson[HNEPDefine::ROOM_NAME] = m_cfg->localInfoConf.RoomName;
    return true;
  }
  return false;
}

//设置动态参数
bool HNEPCenter::SetDynamicOption(const XnorthOption& northOption, std::string& result) {
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  bool updateFlag = m_clientMgr->GetClientOption(northOption.id(), optionJson);
  if (GetFixedOption(optionJson)) updateFlag = true;
  if (GetGlobalOption(optionJson)) updateFlag = true;
  // if (m_ftpServerMgr->GetOption(optionJson)) updateFlag = true;

  //可能被SC修改的信息
  if (m_server->GetOption(optionJson)) updateFlag = true;
  if (updateFlag) {
    XnorthOption northOptionCopy;
    northOptionCopy.CopyFrom(northOption);
    northOptionCopy.set_option(optionJson.dump());
    result = northOptionCopy.SerializeAsString();
    return true;
  }
  return false;
}

//一次性检查临时区域的所有文件,有更新的就移动
bool HNEPCenter::CheckUploadedFile(const XnorthOption& northOption, std::string& result) {
  bool loadFlag = false;
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
  //由于连接信息并不会显示文件名称,失败时直接将文件改成默认名称即可
  // SC WSDL文件先不管,防止id冲突时文件放错目录
  auto FSU_wsdlNameIt = optionJson.find(HNEPDefine::FSU_WSDL);
  auto initMapNameIt = optionJson.find(HNEPDefine::INIT_MAP);
  if (FSU_wsdlNameIt != optionJson.end() && !FSU_wsdlNameIt->empty()) {
    if (BCenter::CheckUploadedFile(*FSU_wsdlNameIt, m_cfg->commonConf.serverConf.SUwsdlName,
                                   HNEPDefine::DEFAULT_FILE_NAME, m_cfg->commonConf.BNorthHome)) {
      loadFlag = true;
      optionJson[HNEPDefine::FSU_WSDL] = m_cfg->commonConf.serverConf.SUwsdlName;
    }
  }

  if (initMapNameIt != optionJson.end() && !initMapNameIt->empty()) {
    if (BCenter::CheckUploadedFile(*initMapNameIt, m_cfg->commonConf.fileConf.initMap, HNEPDefine::DEFAULT_FILE_NAME,
                                   m_cfg->commonConf.BNorthHome)) {
      loadFlag = true;
      optionJson[HNEPDefine::INIT_MAP] = m_cfg->commonConf.fileConf.initMap;
      if (!ResourceMgr::GetInstance()->LoadCSVResource(m_cfg->commonConf.BNorthHome +
                                                       m_cfg->commonConf.fileConf.initMap))
        return false;
    }
  }

  if (loadFlag) {
    XnorthOption cvtOption;
    cvtOption.CopyFrom(northOption);
    cvtOption.set_option(optionJson.dump());
    result = cvtOption.SerializeAsString();
  }
  return true;
}

int HNEPCenter::GetCfgFileContent(const std::string& fileName, std::string& result) {
  std::string filePath = m_cfg->commonConf.BNorthHome + fileName;
  return bnorth_util::ParseJsonFile(filePath, result) ? SUCCESS_X : NOT_EXIST_ERROR;
}

//获取客户端配置列表信息，需要的字段详见columnSchema.json
void HNEPCenter::GetClientOptions(std::string& result) {
  nlohmann::json resultJson = GetSuccessMsg();
  auto& arrayJson = resultJson["clientList"] = nlohmann::json::array();
  for (auto& [clientID, clientPtr] : m_clientMgr->GetAllClients()) {
    nlohmann::json clientConfig{{"id", clientID}};
    auto& optionJson = clientConfig["option"];
    clientPtr->GetOption(optionJson, false);
    optionJson["name"] = clientPtr->GetName();
    optionJson["status"] = HNEPClient::GetStatusDescription(clientPtr->GetClientState());

    optionJson[HNEPDefine::FSU_ID] = m_cfg->localInfoConf.FSUID;
    optionJson[HNEPDefine::FSU_MAC] = m_cfg->localInfoConf.FSUMAC;
    arrayJson.emplace_back(clientConfig);
  }
  result = resultJson.dump();
}

//获取调试配置
void HNEPCenter::GetDebugConfig(std::string& result) {
  nlohmann::json configJson;
  configJson["commandList"] = m_cfg->debugConf.commandList;
  configJson["debugInterval"] = m_cfg->debugConf.debugInterval;
  result = configJson.dump();
}

}  // namespace xboard
}  // namespace xbrother