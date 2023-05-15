#include "b_center.h"

#include <iostream>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

//指定Server的类型和ClientMgr，加载配置文件初始化
// PS:只做一次性的初始化，原则上不应该开启任何线程
template <typename TServer, typename TClientMgr>
int BCenter::InitNorth(const std::string& northName, INorthPlatform* pl) {
  m_northName = northName;
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  //加载配置文件
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/" + m_northName + "/config.json";
#else
      "/xbrother/app/xtemplate/norths/" + m_northName + "/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    Error("bnorth can not found config file: {}", cfgFilePath);
    return CONFIG_ERROR;
  }
  //应用配置
  xpack::json::decode_file(cfgFilePath, *m_cfg);

  m_server = std::make_unique<TServer>(m_cfg->serverConf.processThreadNum);
  m_server->InitRoute();

  m_clientMgr = std::make_unique<TClientMgr>();
  m_alarmMgr = std::make_shared<BAlarmMgr>();
  m_storageMgr = std::make_shared<StorageMgr>();

  auto indexPath = m_cfg->BNorthHome + m_cfg->fileConf.indexConfig;
  if (!ResourceMgr::GetInstance()->Init(indexPath)) return CONFIG_ERROR;
  auto initMapPath = m_cfg->BNorthHome + m_cfg->fileConf.initMap;
  if (!ResourceMgr::GetInstance()->LoadCSVResource(initMapPath)) return CONFIG_ERROR;

  m_spotCache = ResourceMgr::GetInstance()->GetSpotCache();

  //告警规则测试
  AlarmRuleTest();
  //存储规则测试
  StorageRuleTest();

  return SUCCESS_X;
}

void BCenter::AlarmRuleTest() {
  std::string reId = "0_1_1";
  TelcomRule alarmRule;
  alarmRule.alarmLevel = 1;
  alarmRule.alarmOperator = ">";
  alarmRule.endDelay = 10;
  alarmRule.startDelay = 10;
  alarmRule.threshold = 10;
  alarmRule.hysteresis = 0;
  std::string strRule;
  AlarmDataConvert::Rule2Json(alarmRule, strRule);
  m_alarmMgr->AddRule(reId, strRule, "alarm");
}

void BCenter::StorageRuleTest() {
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

// bool BCenter::InitSubSpotValue() {

int BCenter::SubscribeSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeValue failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeValue success");
  return SUCCESS_X;
}

int BCenter::SubscribeEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeEvent failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeEvent success");
  return SUCCESS_X;
}

int BCenter::StartThreads() {
  if (m_runFlag) return SUCCESS_X;
  m_runFlag = true;

  Info("{}", __FUNCTION__);
  int ret;
  if ((ret = SubscribeSpotValue()) != SUCCESS_X) return ret;
  if ((ret = SubscribeEvent()) != SUCCESS_X) return ret;

  if (m_valueThread.joinable()) m_valueThread.join();
  std::thread thread_recv_value(&BCenter::RecvSpotValue, this);
  m_valueThread.swap(thread_recv_value);

  if (m_eventThread.joinable()) m_eventThread.join();
  std::thread thread_recv_event(&BCenter::RecvEvent, this);
  m_eventThread.swap(thread_recv_event);
}

void BCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  m_runFlag = false;
  if (m_valueThread.joinable()) m_valueThread.join();
  if (m_eventThread.joinable()) m_eventThread.join();
}

//更新北向配置和系统启动时均会调用
int BCenter::UpdateOption(const XnorthOption& option) {
  nlohmann::json optionJson;
  try {
    optionJson = nlohmann::json::parse(option.option());
  } catch (const std::exception& e) {
    Error("parse bnorth option error:{}", e.what());
    return PARAMS_ERROR;
  };
  // TODO:优化更新配置和启动细节
  m_server->UpdateOption(optionJson);
  m_server->Start();
  auto clientPtr = m_clientMgr->GetClient(option.id());
  if (clientPtr) {
    clientPtr->UpdateOption(optionJson);
    clientPtr->Start();
  } else {
    m_clientMgr->AddClient(option.id(), optionJson);
  }
  return StartThreads();
}

//在点表变更时被调用
int BCenter::RefreshOption(const XnorthOption& option) { return SUCCESS_X; }

//页面心跳调用
int BCenter::GetOptionStatus(const XnorthOption& option, std::string& status) { return SUCCESS_X; }

//删除北向配置
int BCenter::DeleteOption(const XnorthOption& option) {
  m_clientMgr->DeleteClient(option.id());
  if (m_clientMgr->Empty()) {
    m_server->Stop();
    StopThreads();
  }
  return SUCCESS_X;
}

//系统退出时，停止所有北向并释放资源
int BCenter::FreeNorth() {
  m_clientMgr->Clear();
  m_server->Stop();
  StopThreads();
  return SUCCESS_X;
}

int BCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                             std::string& result) {
  return SUCCESS_X;
}

int BCenter::LssuedAlarmRule(const std::string& reId, std::string& rule, const std::string& type,
                             const std::string& op) {
  return m_pl->LssuedAlarmRule(reId, rule, type, op);
}

void BCenter::RecvSpotValue() {
  pthread_setname_np(pthread_self(), "bnorth_value");

  Info("bnorth start receive spot value...");

  bool hasValue = false;
#ifdef PUSHDIRECT
  //使用SpotValueWrapper直接解析,实际是走这里的
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  //没有进一步加工，可认为同PUSHDIRECT
  int spotSize = 0;
  std::string data;
  std::shared_ptr<SpotValue> boardInfo;
  std::shared_ptr<std::vector<SpotValue>> spotValues;
  PushValueReq request;
#endif

  while (m_runFlag) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    if (hasValue) {
      UpdateValue(wrapper->boardinfo, wrapper->spotvalues);
    }
#else
    hasValue = m_valueQueue->Pop(data);
    if (hasValue) {
      //解包队列数据，如果失败则直接丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }
      //转成内部结构
      SpotValue_Proto2Agent(request.board(), boardInfo.get());
      spotSize = request.spots_size();
      spotValues->resize(spotSize);
      for (int i = 0; i < spotSize; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues->at(i));
      }
      UpdateValue(boardInfo, spotValues);
    }
#endif
    else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退出线程，自动取消订阅
  m_pl->UnSubscribeValue(m_valueQueue);
  Info("bnorth stop receive spot value");
}

void BCenter::RecvEvent() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //等先拉设备信息

  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int recvCount = 0;
  int listsize = 0;
#ifdef PUSHDIRECT
  std::shared_ptr<EventInfo> wrapper;
#else
  int size = 0;
  std::string data;
  PushValueReq request;
#endif

  while (m_runFlag) {
#ifdef PUSHDIRECT
    hasValue = m_eventQueue->PopEvent(wrapper);
    listsize = m_eventQueue->EventSize();
#else
    hasValue = m_eventQueue->PopEvent(data);
#endif

    if (hasValue) {
      recvCount++;

#ifdef PUSHDIRECT
      PushEvent(wrapper);
#else
      // PushValue(boardInfo, spotValues);
#endif
    }

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_pl->UnSubscribeEvent(m_eventQueue);

  Info("==========>Stop RecvEvent success");
}

//推送测点数据
void BCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  for (auto& spot : *body.get()) {
    auto handle = m_storageMgr->GetStorageHandle(spot.resource_id);
    if (handle) handle->Storage(spot);
  }
}

//更新测点值
void BCenter::UpdateValue(const std::shared_ptr<SpotValue> boardValue,
                          const std::shared_ptr<std::vector<SpotValue>> spotValues) {
  m_spotCache->UpdateValue(boardValue, spotValues);
}

void BCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  EventInfo ev = *eventInfo.get();
  if (ev.state.status == Status::Born) {
    m_alarmMgr->AddActiveAlarm(ev);
  } else if (ev.state.status == Status::Recover) {
    m_alarmMgr->DelActiveAlarm(ev.guid);
  }

  // test
  /*ActiveMap allAlarm;
  m_alarmMgr->GetAllActiveAlarm(allAlarm);
  std::cout << allAlarm.size() << std::endl;*/
}

}  // namespace xboard
}  // namespace xbrother