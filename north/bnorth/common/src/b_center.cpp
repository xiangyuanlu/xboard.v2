#include "b_center.h"

#include <iostream>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int BCenter::InitNorth(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  if (!InitSubEvent()) {
    return NORTH_CREATE_ERROR;
  }

  m_alarmMgr = std::make_shared<BAlarmMgr>();
  m_storageMgr = std::make_shared<StorageMgr>();

  StartThreads();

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

bool BCenter::InitSubSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != 0) {
    Error("SubscribeValue failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubSpotValue success");
  return true;
}

bool BCenter::InitSubEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != 0) {
    Error("SubscribeEvent failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubEvent success");
  return true;
}

void BCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  m_runSpotValue = true;
  m_runEvent = true;
  std::thread thread_recv_spotvalue(&BCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
  std::thread thread_recv_event(&BCenter::RecvEvent, this);
  thread_recv_event.detach();
}

void BCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  // std::lock_guard<std::mutex> lock(m_mutex);
  m_runSpotValue = false;
  m_runEvent = false;
}

int BCenter::StartOption(const XnorthOption& option) { return SUCCESS_X; }
int BCenter::UpdateOption(const XnorthOption& option) { return SUCCESS_X; }
int BCenter::RefreshOption(const XnorthOption& option) { return SUCCESS_X; }
int BCenter::StopOption(const XnorthOption& option) { return SUCCESS_X; }
int BCenter::GetOptionStatus(const XnorthOption& option, std::string& status) { return SUCCESS_X; }
int BCenter::DeleteOption(const XnorthOption& option) { return SUCCESS_X; }
int BCenter::FreeNorth() { return SUCCESS_X; }

int BCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                             std::string& result) {
  return SUCCESS_X;
}

int BCenter::LssuedAlarmRule(const std::string& reId, std::string& rule, const std::string& type,
                             const std::string& op) {
  return m_pl->LssuedAlarmRule(reId, rule, type, op);
}

void BCenter::RecvSpotValue() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //等先拉设备信息

  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int recvCount = 0;
  int listsize = 0;
#ifdef PUSHDIRECT
  std::shared_ptr<SpotValueWrapper> wrapper;

#else
  int size = 0;
  std::string data;
  SpotValue boardInfo;
  std::vector<SpotValue> spotValues;
  PushValueReq request;
#endif

  while (m_runSpotValue) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    listsize = m_valueQueue->Size();
#else
    hasValue = m_valueQueue->Pop(data);
#endif

    if (hasValue) {
      recvCount++;
#ifndef PUSHDIRECT
      //解包队列数据，如果失败丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }

      //转成内部结构
      SpotValue_Proto2Agent(request.board(), &boardInfo);
      size = request.spots_size();
      spotValues.resize(size);
      for (int i = 0; i < size; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
      }

#endif

#ifdef PUSHDIRECT

      PushValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      // PushValue(boardInfo, spotValues);
#endif
    }

#ifdef PUSHDIRECT
    // if (boardInfo) delete boardInfo;
    // if (spotValues) delete spotValues;
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);

  Info("==========>Stop RecvSpotValue success");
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

  while (m_runEvent) {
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