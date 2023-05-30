#include "CTC_center.h"

#include <unistd.h>

#include "CTC_client.h"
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
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

using namespace ctc;

//初始化平台、加载配置文件和必须的初始化 PS:只做一次性的初始化，原则上不应该开启任何线程
int CTCCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/CTCBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != F_OK) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return CONFIG_ERROR;
  }
  ResourceMgr::GetInstance()->RegisterParseNotic("AlarmResource",
                                                 std::bind(&CTCCenter::ParseRule, this, std::placeholders::_1));
  //应用配置
  m_cfg = std::make_unique<CTCConf>();
  m_cfg->runtimeServerConf = std::make_shared<SoapServerConf>();
  xpack::json::decode_file(cfgFilePath, *m_cfg);

  m_clientMgr = std::make_shared<BClientMgr>(m_cfg->commonConf.clientConf, m_cfg->commonConf.BNorthHome);
  m_server = std::make_unique<CTCServer>(m_cfg->commonConf.serverConf.processThreadNum, m_cfg->commonConf.BNorthHome);
  m_server->Init(m_cfg->runtimeServerConf);

  auto storagePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.dbConfig;
  auto SUID = m_cfg->localInfoConf.SUID;
  m_storageMgr = std::make_shared<StorageMgr>(storagePath, SUID);

  auto indexPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.indexConfig;
  if (!ResourceMgr::GetInstance()->Init(indexPath)) return CONFIG_ERROR;
  auto initMapPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.initMap;
  if (!ResourceMgr::GetInstance()->LoadCSVResource(initMapPath)) return CONFIG_ERROR;

  auto stdOptionFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  StdOptionMgr::GetInstance().LoadStdFile(stdOptionFile);

  auto ftpCfgPath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.ftpConfig;
  m_ftpServerMgr = std::make_shared<BFtpServerMgr>(ftpCfgPath);
  m_ftpServerMgr->Init();

  return SUCCESS_X;
}

bool CTCCenter::GetStdConfig2Ftp() {
  std::string instanceFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.SUConfigInstance;
  std::string stdSPConfigOption = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPConfigOption;
  std::string StdSPDic = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.StdSPDic;
  if (!ResourceMgr::GetInstance()->GetSUConfigInstance(instanceFile) || !xbrother::util::FileExist(stdSPConfigOption) ||
      !xbrother::util::FileExist(StdSPDic)) {
    return false;
  }
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpConfigPath = stpRootPath + "/SCHEMECONFIG/DOWNLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpConfigPath);
  std::string strCmd = "cp " + instanceFile + " " + stdSPConfigOption + " " + StdSPDic + " " + ftpConfigPath;
  system(strCmd.c_str());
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
  system(strCmd.c_str());
  return true;
}
bool CTCCenter::GetHistoryDataFile() {
  auto strTmpDate = xbrother::util::GetDateFileName();
  auto date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  auto loacalPath = "/home/xbrother/tmpHistory/" + date;
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/TODAYHISDATA/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string strCmd = "cp -r " + loacalPath + " " + ftpDataFile;
  system(strCmd.c_str());
  return true;
}

bool CTCCenter::GetFactoryConfig(std::vector<std::string>& filesPath) {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/";
  xbrother::util::MakePath(ftpDataFile);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.FactoryConfig;
  std::string strCmd = "cp " + localFactoryFile + " " + ftpDataFile;
  system(strCmd.c_str());
  filesPath.push_back(localFactoryFile);
  return true;
}

bool CTCCenter::SetFactoryConfig(const std::vector<std::string>& filesPath) {
  auto stpRootPath = m_ftpServerMgr->GetLocalPath();
  std::string ftpDataFile = stpRootPath + "/FACTORYCONFIG/UPLOAD/" + m_cfg->localInfoConf.SUID + "/" +
                            m_cfg->commonConf.fileConf.FactoryConfig;
  xbrother::util::MakePath(ftpDataFile);
  std::string localFactoryFile = m_cfg->commonConf.BNorthHome;
  std::string strCmd = "cp " + ftpDataFile + " " + localFactoryFile;
  system(strCmd.c_str());
  return true;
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
int CTCCenter::GetOptionStatus(const XnorthOption& option, std::string& status) { return SUCCESS_X; }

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

int CTCCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                               std::string& result) {
  if (url == "import") {
    //导出文件
    // su.wsdl,sc.wsdl,init_map.csv
    result = m_cfg->commonConf.BNorthHome + params;
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    //上传文件
    result = m_cfg->commonConf.BNorthHome + "temp/" + params;
    return SUCCESS_X;
  } else if (url == "linkSchema") {
    if (!GetLinkSchema(result)) {
      return CONFIG_ERROR;
    }
    return SUCCESS_X;
  } else if (url == "commandSchema") {
    if (!GetCommandSchema(result)) {
      return CONFIG_ERROR;
    }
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
  }
  return SUCCESS_X;
}

//更新服务端运行时配置：报文模板、端口、路径、白名单
//需要时再更新：有配置更新时返回true
bool CTCCenter::UpdateServerOption(const nlohmann::json& sourceJson) {
  //完全信任前端配置的内容
  bool updateFlag = false;
  auto& serverConf = m_cfg->runtimeServerConf;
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

bool CTCCenter::GetLinkSchema(std::string& result) {
  std::string filePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.linkSchema;
  return bnorth_util::ParseJsonFile(filePath, result);
}

bool CTCCenter::GetCommandSchema(std::string& result) {
  std::string filePath = m_cfg->commonConf.BNorthHome + m_cfg->commonConf.fileConf.commandSchema;
  return bnorth_util::ParseJsonFile(filePath, result);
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