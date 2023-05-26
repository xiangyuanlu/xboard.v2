#include "CTC_center.h"

#include <unistd.h>

#include "CTC_client.h"
#include "CTC_define.h"
#include "CTC_stdconfig_option.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"
#include "src/common_util.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

using namespace ctc;

//初始化平台、加载配置文件和必须的初始化 PS:只做一次性的初始化，原则上不应该开启任何线程
int CTCCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;
  if (!InitConfig()) return CONFIG_FILE_NOT_FOUND;

  m_clientMgr = std::make_shared<BClientMgr>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome);
  m_server = std::make_unique<CTCServer>(m_cfg->commonConf.serverConf.processThreadNum, m_cfg->commonConf.BNorthHome);
  m_server->Init(m_cfg->serverOption);

  auto indexPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.indexConfig;
  if (!ResourceMgr::GetInstance()->Init(indexPath)) return CONFIG_ERROR;
  auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
  if (!ResourceMgr::GetInstance()->LoadCSVResource(initMapPath)) return CONFIG_ERROR;

  // StdOptionMgr::GetInstance().LoadStdFile();

  // std::string instanceFile = m_cfg->commonConf.BNorthHome + "SUConfigInstance.xml";
  // ResourceMgr::GetInstance()->GetSUConfigInstance(instanceFile);

  return SUCCESS_X;
}

void CTCCenter::AlarmRuleTest() {
  std::string reId = "0_1_1";
  TelcomRule alarmRule;
  alarmRule.alarmLevel = 1;
  alarmRule.alarmOperator = ">";
  alarmRule.endDelay = 10;
  alarmRule.startDelay = 10;
  alarmRule.threshold = 10;
  alarmRule.hysteresis = 0;
  std::string strRule;
  AlarmDataConvert::CTCRule2Json(alarmRule, strRule);
  m_alarmMgr->AddRule(reId, strRule, "alarm");
}

void CTCCenter::StorageRuleTest() {
  std::string reId = "0_1_1";
  StorageRule rule;
  rule.reId = "0_1";
  rule.ruleId = "444245";
  rule.absoluteVal = 1.0f;
  rule.intervalVal = 0.0f;
  rule.percentVal = 0.0f;
  rule.storageReftime = "";
  rule.type = 1;
  std::string strRule;
  StorageDataConvert::Storage2Json(rule, strRule);
  m_storageMgr->AddStorageRule(reId, strRule);
}

//更新北向配置和系统启动时均会调用
int CTCCenter::UpdateOption(const XnorthOption& option) {
  Info("bnorth: UpdateOption:{}", option.DebugString());
  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("parse bnorth option error:{}", e.what());
    return PARAMS_ERROR;
  };
  m_cfg->localInfoConf.SUIP = optionJson["SU_IP"];
  m_cfg->localInfoConf.SUID = optionJson["SU_ID"];
  if (UpdateServerOption(optionJson) && !m_server->Update()) return CONFIG_ERROR;
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (clientPtr) {
    clientPtr->UpdateOption(optionJson);
  } else {
    //如果su.wsdl文件存在（上传了新的）将该文件迁移到客户端目录
    std::string wsdlPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.clientConf.SCwsdlName;
    if (access(wsdlPath.c_str(), F_OK) == F_OK) {
      std::string targetPath = m_cfg->commonConf.BNorthHome + option.id() + "/";
      std::string cmd =
          "mkdir -p " + targetPath + "&& mv " + wsdlPath + " " + targetPath + m_cfg->commonConf.clientConf.SCwsdlName;
      if (0 != system(cmd.c_str())) {
        Error("bnorth: executed command: {} failed", cmd);
        return UNKNOW_ERROR;
      }
    }
    m_clientMgr->AddClient<CTCClient>(option.id(), optionJson);
  }

  return StartPlatformThreads();
}

//在点表变更时被调用
int CTCCenter::RefreshOption(const XnorthOption& option) { return SUCCESS_X; }

//页面心跳调用
int CTCCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (!clientPtr) return PARAMS_ERROR;
  auto clientState = clientPtr->GetClientState();
  if (clientState < BClientState::Serving) {
    status = "初始化";
  } else if (clientState < BClientState::BadServer) {
    status = "通信正常";
  } else if (clientState < BClientState::Destroyed) {
    status = "通信异常";
  } else {
    status = "未知状态";
  }
  return SUCCESS_X;
}

//删除北向配置
int CTCCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) {
    m_server->Stop();
    StopPlatformThreads();
  }
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int CTCCenter::FreeNorth() {
  m_clientMgr->Clear();
  m_server->Stop();
  StopPlatformThreads();
  return SUCCESS_X;
}

/*拓展接口,url各参数代表的功能:
export:导出文件路径
import:导入文件路径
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
    // su.wsdl,sc.wsdl,init_map.csv
    result = m_cfg->commonConf.BNorthHome + params;
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    //上传文件
    result = m_cfg->commonConf.BNorthHome + "temp/" + params;
    return SUCCESS_X;
  } else if (url == "dynamicOption") {
    //动态参数
    SetDynamicOption(option, result);
    return SUCCESS_X;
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
    //将文件从临时目录移动到使用的目录
    bool loadFlag = false;
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
    std::string SU_wsdlName = optionJson["SU_wsdl"];
    std::string SC_wsdlName = optionJson["SC_wsdl"];
    std::string initMapName = optionJson["initMap"];
    if (SU_wsdlName != "su.wsdl" && SU_wsdlName != "请先上传文件") {
      std::string cmd =
          "mv " + m_cfg->commonConf.BNorthHome + "temp/su.wsdl " + m_cfg->commonConf.BNorthHome + "su.wsdl";
      if (0 != system(cmd.c_str())) {
        optionJson["SU_wsdl"] = "请先上传文件";
        return UNKNOW_ERROR;
      }
      optionJson["SU_wsdl"] = "su.wsdl";
      loadFlag = true;
    }
    if (SC_wsdlName != "sc.wsdl" && SC_wsdlName != "请先上传文件") {
      std::string cmd =
          "mv " + m_cfg->commonConf.BNorthHome + "temp/sc.wsdl " + m_cfg->commonConf.BNorthHome + "sc.wsdl";
      if (0 != system(cmd.c_str())) {
        optionJson["SU_wsdl"] = "请先上传文件";
        return UNKNOW_ERROR;
      }
      optionJson["SC_wsdl"] = "sc.wsdl";
      loadFlag = true;
    }
    if (initMapName != "init_map.csv" && initMapName != "请先上传文件") {
      std::string cmd =
          "mv " + m_cfg->commonConf.BNorthHome + "temp/init_map.csv " + m_cfg->commonConf.BNorthHome + "init_map.csv";
      if (0 != system(cmd.c_str())) {
        optionJson["SU_wsdl"] = "请先上传文件";
        return UNKNOW_ERROR;
      }
      optionJson["initMap"] = "init_map.csv";
      loadFlag = true;
    }
    if (loadFlag) {
      XnorthOption northOption;
      northOption.CopyFrom(option);
      northOption.set_option(optionJson.dump());
      result = northOption.SerializeAsString();
    }
    return SUCCESS_X;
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
  }
  return SUCCESS_X;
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
  m_cfg->localInfoConf.softwareVersion = util::GetAU02Version();
  m_cfg->localInfoConf.hardwareModel = util::GetHardwareModel();
  return true;
}

//更新服务端运行时配置：报文模板、端口、路径、白名单
//需要时再更新：有配置更新时返回true
bool CTCCenter::UpdateServerOption(const nlohmann::json& sourceJson) {
  //完全信任前端配置的内容
  bool updateFlag = false;
  auto& serverConf = m_cfg->serverOption;
  //模板配置
  auto inputTemp = std::string(sourceJson[CTCDefine::SU_INPUT_TEMPLATE]);
  auto outputTemp = std::string(sourceJson[CTCDefine::SU_OUTPUT_TEMPLATE]);
  //如果报文模板参数都为空，就用wsdl解析报文模板
  if (inputTemp.empty() || outputTemp.empty()) {
    updateFlag = true;
  } else {
    // TODO：提高比较效率
    if (serverConf->inputTemplate != inputTemp || serverConf->outputTemplate != outputTemp) {
      serverConf->inputTemplate = inputTemp;
      serverConf->outputTemplate = outputTemp;
      updateFlag = true;
    }
  }
  auto port = std::string(sourceJson[CTCDefine::SU_PORT]);
  auto address = std::string(sourceJson[CTCDefine::SU_ADDRESS]);
  auto whiteList = std::string(sourceJson[CTCDefine::WHITE_LIST]);
  if (port != serverConf->port || address != serverConf->address) {
    updateFlag = true;
  }
  serverConf->port = port;
  serverConf->address = address;
  //由于页面不能配置白名单，但重启后要重新读，故只在服务没启动时尝试更新
  if (!m_runFlag && !whiteList.empty()) {
    util::SplitString(whiteList, ";", serverConf->whiteList);
  }
  return updateFlag;
}

//设置动态参数
void CTCCenter::SetDynamicOption(const XnorthOption& northOption, std::string& result) {
  nlohmann::json optionJson = nlohmann::json::parse(northOption.option());
  if (!m_clientMgr->GetClientOption(northOption.id(), optionJson)) return;
  // SU信息,每个AU02都不一样
  optionJson[CTCDefine::HARDWARE_MODEL] = m_cfg->localInfoConf.hardwareModel;
  optionJson[CTCDefine::HARDWARE_VERSION] = m_cfg->localInfoConf.hardwareVersion;
  optionJson[CTCDefine::SOFTWARE_VERSION] = m_cfg->localInfoConf.softwareVersion;
  //可能被SC修改的信息
  optionJson[CTCDefine::WHITE_LIST] = m_server->GetWhiteListString();

  XnorthOption northOptionCopy;
  northOptionCopy.CopyFrom(northOption);
  northOptionCopy.set_option(optionJson.dump());
  result = northOptionCopy.SerializeAsString();
}

int CTCCenter::GetCfgFileContent(const std::string& fileName, std::string& result) {
  std::string filePath = m_cfg->commonConf.BNorthHome + fileName;
  return bnorth_util::ParseJsonFile(filePath, result) ? SUCCESS_X : NOT_EXIST_ERROR;
}

void CTCCenter::GetDebugConfig(std::string& result) {
  nlohmann::json configJson;
  configJson["commandList"] = m_cfg->debugConf.commandList;
  configJson["debugInterval"] = m_cfg->debugConf.debugInterval;
  result = configJson.dump();
}

}  // namespace xboard
}  // namespace xbrother