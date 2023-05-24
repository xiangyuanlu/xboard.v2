#include "CTC_center.h"

#include "CTC_stdconfig_option.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

//初始化平台、加载配置文件和必须的初始化 PS:只做一次性的初始化，原则上不应该开启任何线程
int CTCCenter::InitNorth(INorthPlatform* pl) {
  int ret = InitPlatform(pl);
  if (ret != SUCCESS_X) return ret;
  m_cfg = std::make_shared<BNorthConf>();
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/CTCBNorth/config.json";
#else
      "/xbrother/app/xtemplate/norths/CTCBNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return CONFIG_ERROR;
  }
  //应用配置
  xpack::json::decode_file(cfgFilePath, *m_cfg);

  m_clientMgr = std::make_unique<CTCClientMgr>(m_cfg->clientConf);
  m_server = std::make_unique<CTCServer>(m_cfg->serverConf.processThreadNum);
  m_server->InitRoute();

  auto indexPath = m_cfg->BNorthHome + m_cfg->fileConf.indexConfig;
  if (!ResourceMgr::GetInstance()->Init(indexPath)) return CONFIG_ERROR;
  auto initMapPath = m_cfg->BNorthHome + m_cfg->fileConf.initMap;
  if (!ResourceMgr::GetInstance()->LoadCSVResource(initMapPath)) return CONFIG_ERROR;

  StdOptionMgr::GetInstance().LoadStdFile();

  // test
  std::string instanceFile = m_cfg->BNorthHome + "SUConfigInstance.xml";
  ResourceMgr::GetInstance()->GetSUConfigInstance(instanceFile);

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
  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("parse bnorth option error:{}", e.what());
    return PARAMS_ERROR;
  };
  // TODO:优化更新配置和启动细节
  if (!m_server->UpdateOption(optionJson)) return CONFIG_ERROR;
  m_server->Start();
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (clientPtr) {
    clientPtr->UpdateOption(optionJson);
    clientPtr->Start();
  } else {
    m_clientMgr->AddClient(option.id(), optionJson);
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
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother