#include "CTC_center.h"

#include <unistd.h>

#include "CTC_define.h"
#include "CTC_enum.h"
#include "CTC_stdconfig_option.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"
#include "src/common_util.h"
#include "storage/CTC/ctc_storage_mgr.h"

namespace xbrother {
namespace xboard {

using namespace ctc;

//初始化平台、加载配置文件和必须的初始化 PS:只做一次性的初始化，原则上不应该开启任何线程
int CTCCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;

  if (!InitConfig()) return CONFIG_FILE_NOT_FOUND;
  auto indexPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.indexConfig;
  if (!ResourceMgr::GetInstance()->Init(indexPath) || !m_indexer.Load()) {
    Error("bnorth: resource index config failed, source file:{}", indexPath);
    return CONFIG_ERROR;
  }

  ResourceMgr::GetInstance()->RegisterParseNotic("AlarmResource",
                                                 std::bind(&CTCCenter::ParseRule, this, std::placeholders::_1));

  m_clientMgr = std::make_shared<BClientMgr<CTCClient>>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome);
  m_server = std::make_unique<CTCServer>(m_cfg->commonConf.serverConf.processThreadNum,
                                         m_cfg->commonConf.BNorthHome + m_cfg->commonConf.serverConf.SUwsdlName);
  m_server->Init(m_cfg->serverOption);

  auto storagePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.dbConfig;
  auto SUID = m_cfg->localInfoConf.SUID;
  auto fileParamPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.fileConfig;
  m_storageMgr = std::make_shared<CTCStorageMgr>(storagePath, fileParamPath, SUID);
  m_storageMgr->Init();

  m_alarmMgr = std::make_shared<BAlarmMgr>();
  m_alarmMgr->Init();
  SetCallBack();

  auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
  ResourceMgr::GetInstance()->LoadCSVResource(initMapPath);

  auto stdOptionFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  StdOptionMgr::GetInstance().LoadStdFile(stdOptionFile);

  auto ftpCfgPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.ftpConfig;
  m_ftpServerMgr = std::make_shared<BFtpServerMgr>(ftpCfgPath);
  m_ftpServerMgr->Init();

  m_startFlag = true;
  if (m_loopThread.joinable()) m_loopThread.join();
  std::thread thread_loop(&CTCCenter::TimeLoop, this);
  m_loopThread.swap(thread_loop);

  return SUCCESS_X;
}

void CTCCenter::TimeLoop() {
  while (m_startFlag) {
    UploadUnreportedAlarms();
    std::unique_lock<std::mutex> lock(m_loopMtx);
    m_loopVar.wait_for(lock, std::chrono::seconds(30));
    // usleep(30 * 1000);
  }
}

void CTCCenter::UploadUnreportedAlarms() {
  std::vector<EventInfo> events;
  const int maxCount = 50;
  BCenter::GetAlarmMgr()->GetNotUpLoad(events, maxCount);
  if (events.empty()) return;
  for (auto clientIt : m_clientMgr->GetAllClients()) {
    clientIt.second->UploadUnreportedAlarms(events);
  }
}

bool CTCCenter::GetStdConfig2Ftp() {
  std::string instanceFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.SUConfigInstance;
  std::string stdSPConfigOption = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  std::string StdSPDic = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPDic;
  auto GUID = m_cfg->localInfoConf.SUID;
  if (!ResourceMgr::GetInstance()->GetSUConfigInstance(instanceFile, GUID) ||
      !xbrother::util::FileExist(stdSPConfigOption) || !xbrother::util::FileExist(StdSPDic)) {
    Error("file not exist!");
    return false;
  }
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpConfigPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpConfigPath);
  std::string strCmd = "cp " + instanceFile + " " + stdSPConfigOption + " " + StdSPDic + " " + ftpConfigPath;
  if (system(strCmd.c_str()) == -1) {
    Error("cp GetStdConfig2Ftp error:{}", strCmd);
    return false;
  }
  return true;
}

bool CTCCenter::SetStdConfigFromFtp() {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpConfigPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID + "/";
  std::string instanceFile = ftpConfigPath + m_cfg->commonConf.fileConf.SUConfigInstance;
  std::string stdSPConfigOptionFile = ftpConfigPath + m_cfg->commonConf.fileConf.StdSPConfigOption;
  std::string StdSPDicFile = ftpConfigPath + m_cfg->commonConf.fileConf.StdSPDic;
  std::string strCmd =
      "cp " + instanceFile + " " + stdSPConfigOptionFile + " " + StdSPDicFile + " " + m_cfg->commonConf.BNorthHome;
  if (system(strCmd.c_str()) == -1) {
    Error("cp SetStdConfigFromFtp error:{}", strCmd);
    return false;
  }
  return true;
}
bool CTCCenter::GetHistoryDataFile() {
  auto strTmpDate = xbrother::util::GetDateFileName();
  auto date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  auto loacalPath = "/home/xbrother/tmpData/Spot/" + date;
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/TODAYHISDATA/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string strCmd = "cp -r " + loacalPath + " " + ftpDataFile;
  if (system(strCmd.c_str()) == -1) {
    Error("cp GetHistoryDataFile error:{}", strCmd);
    return false;
  }
  return true;
}

bool CTCCenter::GetFactoryConfig(std::vector<std::string>& filesPath) {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.FactoryConfig;
  std::string strCmd = "cp " + localFactoryFile + " " + ftpDataFile;
  if (system(strCmd.c_str()) == -1) {
    Error("cp GetFactoryConfig error:{}", strCmd);
    return false;
  }
  filesPath.push_back(localFactoryFile);
  return true;
}

bool CTCCenter::SetFactoryConfig(const std::vector<std::string>& filesPath) {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataPath = stpRootPath + "/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  std::string ftpDataFile = ftpDataPath + m_cfg->commonConf.fileConf.FactoryConfig;
  xbrother::util::MakePath(ftpDataPath);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome;
  std::string strCmd = "cp " + ftpDataFile + " " + localFactoryFile;
  if (system(strCmd.c_str()) == -1) {
    Error("cp SetFactoryConfig error:{}", strCmd);
    return false;
  }
  return true;
}

//更新北向配置和系统启动时均会调用
int CTCCenter::UpdateOption(const XnorthOption& option) {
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

  auto SU_wsdlNameIt = optionJson.find(CTCDefine::SU_WSDL);
  //检查是否重复创建
  if (SU_wsdlNameIt != optionJson.end() && clientPtr) {
    //只有在创建时上传SU WSDL文件，如果文件名存在且客户端也存在，则认为冲突
    Error("bnorth: confilct id: ", option.id());
    return NORTH_ALREAD_EXIST;
  }
  auto SC_wsdlNameIt = optionJson.find(CTCDefine::SC_WSDL);
  auto initMapNameIt = optionJson.find(CTCDefine::INIT_MAP);
  //检查文件：检查文件名
  if (((SU_wsdlNameIt != optionJson.end()) && (*SU_wsdlNameIt != m_cfg->commonConf.serverConf.SUwsdlName)) ||
      ((SC_wsdlNameIt != optionJson.end()) && (*SC_wsdlNameIt != m_cfg->commonConf.clientConf.SCwsdlName)) ||
      ((initMapNameIt != optionJson.end()) && (*initMapNameIt != m_cfg->commonConf.fileConf.initMap))) {
    return CONFIG_FILE_NOT_FOUND;
  }

  if (!UpdateGlobalOption(optionJson)) return CONFIG_ERROR;
  if (!m_server->UpdateOption(optionJson)) return CONFIG_ERROR;
  m_storageMgr->UpdateSUID(m_cfg->localInfoConf.SUID);
  optionJson["name"] = option.name();
  if (clientPtr) {
    if (!clientPtr->UpdateOption(optionJson)) return CONFIG_ERROR;
  } else {
    if (!m_clientMgr->AddClient(option.id(), optionJson)) return CONFIG_ERROR;
  }

  return StartPlatformThreads();
}

//在点表变更时被调用
int CTCCenter::RefreshOption(const XnorthOption& option) { return SUCCESS_X; }

//页面心跳调用
int CTCCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (!clientPtr) {
    Error("bnorth GetOptionStatus: no SUClient ID {}", option.id());
    return PARAMS_ERROR;
  }
  status = CTCClient::GetStatusDescription(clientPtr->GetClientState());
  return SUCCESS_X;
}

//删除北向配置
int CTCCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) {
    Release();
  }
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int CTCCenter::FreeNorth() {
  Stop();
  m_startFlag = false;
  m_loopVar.notify_all();
  if (m_loopThread.joinable()) m_loopThread.join();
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
int CTCCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                               std::string& result) {
  if (url == "export") {
    //导出文件
    //可自定义配置的参数su.wsdl,sc.wsdl,config.csv;在连接信息上固定的参数:initMap
    if (params != CTCDefine::INIT_MAP)
      result = m_cfg->commonConf.BNorthHome + params;
    else
      result = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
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

bool CTCCenter::Control(const std::string& resourceID, const std::string& sValue, std::string& errResult) {
  auto res = BCenter::Control(resourceID, sValue);
  if (res == SUCCESS_X) return true;
  errResult = res == PARAMS_ERROR ? EnmuFailure::CTRL_PARA_ERROR : EnmuFailure::OTHER_ERROR;
  return false;
}

void CTCCenter::SetWhiteList(const std::vector<std::string>& whiteList) {
  std::lock_guard<std::mutex> locker(m_cfg->serverOption->mtx);
  m_cfg->serverOption->whiteList = whiteList;
}

void CTCCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  if (eventInfo->state.status == Status::Born) {
    m_alarmMgr->AddActiveAlarm(*eventInfo);
    for (auto clientIt : m_clientMgr->GetAllClients()) {
      clientIt.second->UploadAlarm(*eventInfo);
    }
  } else if (eventInfo->state.status == Status::Recover) {
    m_alarmMgr->DelActiveAlarm(eventInfo->guid);
  }
}

bool CTCCenter::InitConfig() {
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/CTCBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != F_OK) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return false;
  }
  //应用配置
  m_cfg = std::make_unique<CTCConf>();
  m_cfg->serverOption = std::make_shared<SoapServerOption>();
  xpack102::json::decode_file(cfgFilePath, *m_cfg);
  //创建临时目录
  std::string cmd = "mkdir -p " + m_cfg->commonConf.BNorthHome + "temp";
  system(cmd.c_str());
  m_cfg->localInfoConf.softwareVersion = util::GetAU02Version();
  m_cfg->localInfoConf.hardwareModel = util::GetHardwareModel();
  return true;
}

bool CTCCenter::Stop() {
  m_server->Stop();

  m_clientMgr->Clear();
  m_storageMgr->Clear();
  m_alarmMgr->Clear();
  m_ftpServerMgr->Clear();

  StopPlatformThreads();

  return true;
}

//释放资源,不再使用
int CTCCenter::Release() {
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
bool CTCCenter::UpdateGlobalOption(const nlohmann::json& optionJson) {
  auto SU_IPIt = optionJson.find(CTCDefine::SU_IP);
  auto SU_IDIt = optionJson.find(CTCDefine::SU_ID);
  auto hardwareVersionIt = optionJson.find(CTCDefine::HARDWARE_VERSION);
  if (SU_IPIt == optionJson.end() || SU_IDIt == optionJson.end() || hardwareVersionIt == optionJson.end()) {
    return false;
  }
  m_cfg->localInfoConf.SUID = *SU_IDIt;
  m_cfg->localInfoConf.SUIP = *SU_IPIt;
  m_cfg->localInfoConf.hardwareVersion = *hardwareVersionIt;
  return true;
}

//有更新就返回true
// SU信息,每个AU02都不一样,但同一个B接口的所有连接都是相同的
//用于动态渲染参数
bool CTCCenter::GetFixedOption(nlohmann::json& optionJson) {
  auto hardwareModelIt = optionJson.find(CTCDefine::HARDWARE_MODEL);
  auto softwareVersionIt = optionJson.find(CTCDefine::SOFTWARE_VERSION);

  if (hardwareModelIt == optionJson.end() || softwareVersionIt == optionJson.end() ||
      std::string(*hardwareModelIt) != m_cfg->localInfoConf.hardwareModel ||
      std::string(*softwareVersionIt) != m_cfg->localInfoConf.softwareVersion) {
    optionJson[CTCDefine::HARDWARE_MODEL] = m_cfg->localInfoConf.hardwareModel;
    optionJson[CTCDefine::SOFTWARE_VERSION] = m_cfg->localInfoConf.softwareVersion;
    return true;
  }
  return false;
}

//有更新就返回true
//虽然每个连接都可以独立配置,但实际上是全局配置的信息
//用于动态渲染参数和默认参数
bool CTCCenter::GetGlobalOption(nlohmann::json& optionJson) {
  auto SU_IPIt = optionJson.find(CTCDefine::SU_IP);
  auto SU_IDIt = optionJson.find(CTCDefine::SU_ID);

  auto HARDWARE_VERSIONIt = optionJson.find(CTCDefine::HARDWARE_VERSION);

  auto SU_PORTIt = optionJson.find(CTCDefine::SU_PORT);
  auto SU_ADDRESSIt = optionJson.find(CTCDefine::SU_ADDRESS);

  if (SU_IPIt == optionJson.end() || SU_IDIt == optionJson.end() || HARDWARE_VERSIONIt == optionJson.end() ||
      SU_PORTIt == optionJson.end() || SU_ADDRESSIt == optionJson.end() ||
      std::string(*SU_IPIt) != m_cfg->localInfoConf.SUIP || std::string(*SU_IDIt) != m_cfg->localInfoConf.SUID ||
      std::string(*HARDWARE_VERSIONIt) != m_cfg->localInfoConf.hardwareVersion ||
      std::string(*SU_PORTIt) != m_cfg->serverOption->port ||
      std::string(*SU_ADDRESSIt) != m_cfg->serverOption->address) {
    optionJson[CTCDefine::SU_IP] = m_cfg->localInfoConf.SUIP;
    optionJson[CTCDefine::SU_ID] = m_cfg->localInfoConf.SUID;

    optionJson[CTCDefine::HARDWARE_VERSION] = m_cfg->localInfoConf.hardwareVersion;

    optionJson[CTCDefine::SU_PORT] = m_cfg->serverOption->port;
    optionJson[CTCDefine::SU_ADDRESS] = m_cfg->serverOption->address;
    return true;
  }
  return false;
}

//设置动态参数
bool CTCCenter::SetDynamicOption(const XnorthOption& northOption, std::string& result) {
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  bool updateFlag = m_clientMgr->GetClientOption(northOption.id(), optionJson);
  if (GetFixedOption(optionJson)) updateFlag = true;
  if (GetGlobalOption(optionJson)) updateFlag = true;
  if (m_ftpServerMgr->GetOption(optionJson)) updateFlag = true;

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
bool CTCCenter::CheckUploadedFile(const XnorthOption& northOption, std::string& result) {
  bool loadFlag = false;
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
  //由于连接信息并不会显示文件名称,失败时直接将文件改成默认名称即可
  auto SU_wsdlNameIt = optionJson.find(CTCDefine::SU_WSDL);
  auto SC_wsdlNameIt = optionJson.find(CTCDefine::SC_WSDL);
  auto initMapNameIt = optionJson.find(CTCDefine::INIT_MAP);
  if (SU_wsdlNameIt != optionJson.end() && !SU_wsdlNameIt->empty()) {
    loadFlag = true;
    auto res = BCenter::CheckUploadedFile(*SU_wsdlNameIt, m_cfg->commonConf.serverConf.SUwsdlName,
                                          CTCDefine::DEFAULT_FILE_NAME, m_cfg->commonConf.BNorthHome);
    optionJson[CTCDefine::SU_WSDL] = res ? m_cfg->commonConf.serverConf.SUwsdlName : CTCDefine::DEFAULT_FILE_NAME;
  }
  if (SC_wsdlNameIt != optionJson.end() && !SC_wsdlNameIt->empty()) {
    loadFlag = true;
    //将SC的wsdl文件直接放到客户端目录
    std::string targetDir = m_cfg->commonConf.BNorthHome + northOption.id() + "/";
    std::string cmd = "mkdir -p " + targetDir;
    if (0 == system(cmd.c_str()) &&
        BCenter::CheckUploadedFile(*SC_wsdlNameIt, m_cfg->commonConf.clientConf.SCwsdlName,
                                   CTCDefine::DEFAULT_FILE_NAME, m_cfg->commonConf.BNorthHome, targetDir)) {
      optionJson[CTCDefine::SC_WSDL] = m_cfg->commonConf.clientConf.SCwsdlName;
    } else {
      optionJson[CTCDefine::SC_WSDL] = CTCDefine::DEFAULT_FILE_NAME;
    }
  }
  if (initMapNameIt != optionJson.end() && !initMapNameIt->empty()) {
    loadFlag = true;
    auto res = BCenter::CheckUploadedFile(*initMapNameIt, m_cfg->commonConf.fileConf.initMap,
                                          CTCDefine::DEFAULT_FILE_NAME, m_cfg->commonConf.BNorthHome);
    optionJson[CTCDefine::INIT_MAP] = res ? m_cfg->commonConf.fileConf.initMap : CTCDefine::DEFAULT_FILE_NAME;
    if (!ResourceMgr::GetInstance()->LoadCSVResource(m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap))
      return false;
  }

  if (loadFlag) {
    XnorthOption cvtOption;
    cvtOption.CopyFrom(northOption);
    cvtOption.set_option(optionJson.dump());
    result = cvtOption.SerializeAsString();
  }
  return true;
}

int CTCCenter::GetCfgFileContent(const std::string& fileName, std::string& result) {
  std::string filePath = m_cfg->commonConf.BNorthHome + fileName;
  return bnorth_util::ParseJsonFile(filePath, result) ? SUCCESS_X : NOT_EXIST_ERROR;
}

//获取客户端配置列表信息，需要的字段详见columnSchema.json
void CTCCenter::GetClientOptions(std::string& result) {
  nlohmann::json resultJson = GetSuccessMsg();
  auto& arrayJson = resultJson["clientList"] = nlohmann::json::array();
  for (auto& [clientID, clientPtr] : m_clientMgr->GetAllClients()) {
    nlohmann::json clientConfig{{"id", clientID}};
    auto& optionJson = clientConfig["option"];
    clientPtr->GetOption(optionJson, false);
    optionJson["name"] = clientPtr->GetName();
    optionJson["status"] = CTCClient::GetStatusDescription(clientPtr->GetClientState());

    optionJson[CTCDefine::SU_ID] = m_cfg->localInfoConf.SUID;
    optionJson[CTCDefine::MANUFACTURER] = m_cfg->localInfoConf.manufacturer;
    optionJson[CTCDefine::HARDWARE_MODEL] = m_cfg->localInfoConf.hardwareModel;
    arrayJson.emplace_back(clientConfig);
  }
  result = resultJson.dump();
}

//获取调试配置
void CTCCenter::GetDebugConfig(std::string& result) {
  nlohmann::json configJson;
  configJson["commandList"] = m_cfg->debugConf.commandList;
  configJson["debugInterval"] = m_cfg->debugConf.debugInterval;
  result = configJson.dump();
}
int CTCCenter::ParseRule(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  if (deviceSpots.thirdDid.empty() || deviceSpots.spotProxys.empty()) {
    return SUCCESS_X;
  }
  auto resourceIndexs = ResourceMgr::GetInstance()->GetResourceIndex().GetSourceIndexs();
  auto itDeviceId = resourceIndexs.find(RuleAttributeLabel::THIRDD_ID);
  auto itSpid = resourceIndexs.find(RuleAttributeLabel::SPID);
  auto itReid = resourceIndexs.find(RuleAttributeLabel::RESOURCE_ID);
  auto itSPName = resourceIndexs.find(RuleAttributeLabel::SPNAME);
  auto itNiceName = resourceIndexs.find(RuleAttributeLabel::SPNICENAME);
  auto itDeviceName = resourceIndexs.find(RuleAttributeLabel::DEVICENAME);

  auto itOperator = resourceIndexs.find(RuleAttributeLabel::OPERATOR);
  auto itOptionId = resourceIndexs.find(RuleAttributeLabel::OPTION_ID);
  auto itLevel = resourceIndexs.find(RuleAttributeLabel::ALARM_LEVEL);
  auto itThreshold = resourceIndexs.find(RuleAttributeLabel::ALARM_THRESHOLD);
  auto itStartDelay = resourceIndexs.find(RuleAttributeLabel::START_DELAY);
  auto itEndDelay = resourceIndexs.find(RuleAttributeLabel::END_DELAY);
  auto itPeriod = resourceIndexs.find(RuleAttributeLabel::PERIOD);
  auto itAbsoluteVal = resourceIndexs.find(RuleAttributeLabel::ABSOLUTEVAL);
  auto itRelativeVal = resourceIndexs.find(RuleAttributeLabel::RELATIVEVAL);
  auto itHysteresisl = resourceIndexs.find(RuleAttributeLabel::HYSTERESIS);
  auto itSPType = resourceIndexs.find(RuleAttributeLabel::SPType);
  if (itDeviceId == resourceIndexs.end() || itSpid == resourceIndexs.end() || itReid == resourceIndexs.end() ||
      itSPName == resourceIndexs.end() || itNiceName == resourceIndexs.end() || itDeviceName == resourceIndexs.end() ||
      itOperator == resourceIndexs.end() || itOptionId == resourceIndexs.end() || itLevel == resourceIndexs.end() ||
      itThreshold == resourceIndexs.end() || itStartDelay == resourceIndexs.end() ||
      itEndDelay == resourceIndexs.end() || itPeriod == resourceIndexs.end() || itAbsoluteVal == resourceIndexs.end() ||
      itRelativeVal == resourceIndexs.end() || itHysteresisl == resourceIndexs.end() ||
      itSPType == resourceIndexs.end()) {
    return SUCCESS_X;
  }
  m_alarmMgr->AddDevices(deviceSpots.thirdDid);

  auto rowDataIt = deviceSpots.spotProxys.begin();
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    TelcomRule ruleObj;
    ResourceData resourceData;
    auto ruleData = rowDataIt->second.spotData;

    resourceData.SUID = m_cfg->localInfoConf.SUID;
    resourceData.deviceID = ruleData[itDeviceId->second];
    resourceData.deviceName = ruleData[itDeviceName->second];
    resourceData.SPID = ruleData[itSpid->second];
    resourceData.resourceID = ruleData[itReid->second];
    resourceData.SPName = ruleData[itSPName->second];
    resourceData.SpNiceName = ruleData[itNiceName->second];
    resourceData.operators = ruleData[itOperator->second];
    resourceData.optionID = ruleData[itOptionId->second];
    resourceData.alarmLevel = ruleData[itLevel->second];
    resourceData.alarmThreshold = ruleData[itThreshold->second];
    resourceData.startDelay = ruleData[itStartDelay->second];
    resourceData.endDelay = ruleData[itEndDelay->second];
    resourceData.period = ruleData[itPeriod->second];
    resourceData.absoluteVal = ruleData[itAbsoluteVal->second];
    resourceData.relativeVal = ruleData[itRelativeVal->second];
    resourceData.hysteresis = ruleData[itHysteresisl->second];
    resourceData.SPType = ruleData[itSPType->second];

    auto id = resourceData.deviceID + "-" + resourceData.SPID;
    m_alarmMgr->AddResourceData(id, resourceData);
    rowDataIt++;
    //
    if (EnumType(atoi(resourceData.SPType.c_str())) == EnumType::TI) {
      AlarmDataConvert::Resource2CTCRule(resourceData, ruleObj);
      std::string jsonRule;
      AlarmDataConvert::CTCRule2Json(ruleObj, jsonRule);
      m_alarmMgr->AddRule(resourceData.resourceID, jsonRule, RULETYPE_ALARM);
    }
    //
    if (EnumType(atoi(resourceData.SPType.c_str())) == EnumType::AI ||
        EnumType(atoi(resourceData.SPType.c_str())) == EnumType::DI) {
      StorageRule storageRule;
      std::string strRule;
      StorageDataConvert::ResourceData2StorageRule(resourceData, storageRule);
      StorageDataConvert::Storage2Json(storageRule, strRule);
      m_storageMgr->AddStorageRule(resourceData.resourceID, strRule);
    }
  }

  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother