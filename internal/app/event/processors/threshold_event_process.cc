#include "internal/app/event/processors/threshold_event_process.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int ThresholdEventProcesss::Unmarshal(const std::string& rule) {
  if (rule.empty()) return RETURN_PASS;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);

  m_valueRule.id = ruleJS["name"].get<string>();
  m_valueRule.displayName = ruleJS["display_name"].get<string>();
  m_valueRule.content = ruleJS["content_tpl"].get<string>();
  m_valueRule.level = ruleJS["level"].get<int>();
  // B接口规定告警等级为0则不告警
  m_valueRule.enable = m_valueRule.level != 0;

  m_valueRule.op = ThresholdOperator(ruleJS["trigger_operator"].get<int>());
  m_valueRule.alrmvalue = ruleJS["trigger_threshold"].get<float>();
  m_valueRule.twinkleTime = ruleJS["trigger_time"].get<int>();

  m_valueRule.recoverop = ThresholdOperator(ruleJS["recover_operator"].get<int>());
  m_valueRule.recovervalue = ruleJS["recover_threshold"].get<float>();
  m_valueRule.continuousTime = ruleJS["recover_time"].get<int>();

  if (m_valueRule.op == ThresholdOperator::Gt || m_valueRule.op == ThresholdOperator::Ge) {
    m_valueRule.alarmType = Type::Upper;
  } else if (m_valueRule.op == ThresholdOperator::Lt || m_valueRule.op == ThresholdOperator::Le) {
    m_valueRule.alarmType = Type::Lower1;
  } else {
    m_valueRule.alarmType = Type::Abnormal;
  }

  return 0;
}

//静态阈值算法判断
int ThresholdEventProcesss::Process(const SpotValue& spot) {
  //非val类型（string）的直接过；
  auto valueType = EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return RETURE_FINISH;

  if (!m_valueRule.enable) return RETURE_FINISH;
  m_lastValue = spot;
  bool hasAlarm{false};
  bool hasRecover{false};
  float value = atof(spot.value.c_str());

  ThresholdState spotState;
  GetCurStatus(spotState);
  if (spotState == ThresholdState::Ready) {
    ReadyStatus(value, hasAlarm);
  } else if (spotState == ThresholdState::PreAlarm) {
    PreAlarmStatus(value);
  } else if (spotState == ThresholdState::Alarm) {
    Alarmstatus(value, hasRecover);
  } else if (spotState == ThresholdState::PreRecover) {
    PreRecoverStatus(value);
  }

  if (!hasAlarm && !hasRecover) {
    return RETURE_FINISH;
  }

  MakeEvent(hasAlarm);
  return RETURE_FINISH;
}

void ThresholdEventProcesss::ReadyStatus(float value, bool& alarm) {
  bool hastwinkle = m_valueRule.twinkleTime > 0;
  if (Compare(CompareType::AlarmCompare, value)) {
    if (hastwinkle) {
      if (GetAlarmTimerNode() == NULL) {
        SetCurStatus(ThresholdState::PreAlarm);
        //启动定时器
        // std::cout << "add alarm timer:" << m_lastValue.resource_id
        //          << ",status:" << m_curState << std::endl;
        auto alarmTimer =
            EventApp::GetInstance()->GetTimerMgr()->AddTimer(m_valueRule.twinkleTime * 1000, AlarmTimeOut, this);
        SetAlarmTimerNode(alarmTimer);
      }
    } else {
      alarm = true;
      SetCurStatus(ThresholdState::Alarm);
    }
  }
}

void ThresholdEventProcesss::PreAlarmStatus(float value) {
  if (!Compare(CompareType::AlarmCompare, value)) {
    // std::lock_guard<std::mutex> lock(m_mutexAlarm);
    if (GetAlarmTimerNode() != NULL) {
      ThresholdState curStatus;
      GetCurStatus(curStatus);
      if (curStatus == ThresholdState::PreAlarm) {
        // std::cout << "reset alarm timer:" << m_lastValue.resource_id
        //           << ",status:" << m_curState << std::endl;
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(GetAlarmTimerNode());
        SetAlarmTimerNode(NULL);
        SetCurStatus(ThresholdState::Ready);
      }
    }
  }
}

void ThresholdEventProcesss::Alarmstatus(float value, bool& recove) {
  bool hasContinuous = m_valueRule.continuousTime > 0;
  if (Compare(CompareType::RecoveCompare, value)) {
    if (hasContinuous) {
      if (GetRecoverTimerNode() == NULL) {
        SetCurStatus(ThresholdState::PreRecover);
        //启动定时器
        // std::cout << "add recover timer:" << m_lastValue.resource_id
        //          << ",status:" << m_curState << std::endl;
        auto recoverTimer =
            EventApp::GetInstance()->GetTimerMgr()->AddTimer(m_valueRule.continuousTime * 1000, RecoverTimeOut, this);
        SetRecoverTimerNode(recoverTimer);
      }
    } else {
      recove = true;
      SetCurStatus(ThresholdState::Ready);
    }
  }
}

void ThresholdEventProcesss::PreRecoverStatus(float value) {
  if (!Compare(CompareType::RecoveCompare, value)) {
    // std::lock_guard<std::mutex> lock(m_mutexRecover);
    if (GetRecoverTimerNode() != NULL) {
      ThresholdState curStatus;
      GetCurStatus(curStatus);
      if (curStatus == ThresholdState::PreRecover) {
        // std::cout << "reset recover timer:" << m_lastValue.resource_id
        //           << ",status:" << m_curState << std::endl;
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(GetRecoverTimerNode());
        SetRecoverTimerNode(NULL);
        SetCurStatus(ThresholdState::Alarm);
      }
    }
  }
}

bool ThresholdEventProcesss::Compare(const CompareType& type, float value) {
  ThresholdOperator curOp;
  float threshold{0.f};
  if (type == CompareType::AlarmCompare) {
    curOp = m_valueRule.op;
    threshold = m_valueRule.alrmvalue;
  } else if (type == CompareType::RecoveCompare) {
    curOp = m_valueRule.recoverop;
    threshold = m_valueRule.recovervalue;
  }
  if (curOp == ThresholdOperator::Gt) {
    if (value > threshold)
      return true;
    else
      return false;
  } else if (curOp == ThresholdOperator::Eq) {
    if (value == threshold)
      return true;
    else
      return false;
  } else if (curOp == ThresholdOperator::Lt) {
    if (value < threshold)
      return true;
    else
      return false;
  } else if (curOp == ThresholdOperator::Ge) {
    if (value >= threshold)
      return true;
    else
      return false;
  } else if (curOp == ThresholdOperator::Le) {
    if (value <= threshold)
      return true;
    else
      return false;
  }
  return false;
}

int ThresholdEventProcesss::MakeEvent(bool alarm) {
  EventInfo eventInfo;
  EventBaseInfo baseInfo;
  baseInfo.level = Level(m_valueRule.level);
  // baseInfo.name = m_valueRule.id;
  baseInfo.ruleID = m_valueRule.id;
  baseInfo.threshold = m_valueRule.alrmvalue;
  if (alarm) {
    baseInfo.status = Status::Born;
  } else {
    baseInfo.status = Status::Recover;
  }
  baseInfo.description = m_valueRule.content;
  // baseInfo.type = Type(atoi(m_valueRule.alarmType.c_str()));
  baseInfo.type = m_valueRule.alarmType;  //这里加一个类型
  AssemblyInfo::AssemblyThresholdEventInfo(m_lastValue, eventInfo, baseInfo);

  if (alarm) {
    eventInfo.number = std::to_string(EventApp::GetInstance()->GetEventCount());
    m_bornEventInfo = eventInfo;
    EventApp::GetInstance()->AddEvent(eventInfo);
  } else {
    eventInfo.guid = m_bornEventInfo.guid;
    eventInfo.number = m_bornEventInfo.number;
    eventInfo.state.createtime = m_bornEventInfo.state.createtime;
    EventApp::GetInstance()->RecoveEvent(eventInfo);
  }
  return RETURN_NEXT;
}

void ThresholdEventProcesss::SetCurStatus(ThresholdState status) {
  // std::lock_guard<std::mutex> lock(m_mutexStatus);
  m_curState = status;
}
void ThresholdEventProcesss::GetCurStatus(ThresholdState& status) { status = m_curState; }
void ThresholdEventProcesss::SetAlarmTimerNode(STimerNode* alarmTimer) {
  // std::lock_guard<std::mutex> lock(m_mutexAlarm);
  m_alrmTimer = alarmTimer;
}
STimerNode* ThresholdEventProcesss::GetAlarmTimerNode() { return m_alrmTimer; }
void ThresholdEventProcesss::SetRecoverTimerNode(STimerNode* recoverTimer) {
  // std::lock_guard<std::mutex> lock(m_mutexRecover);
  m_recoverTimer = recoverTimer;
}
STimerNode* ThresholdEventProcesss::GetRecoverTimerNode() { return m_recoverTimer; }

void ThresholdEventProcesss::AlarmTimeOut(void* param) {
  ThresholdEventProcesss* thre = (ThresholdEventProcesss*)param;
  ThresholdState curStatus;
  thre->GetCurStatus(curStatus);
  if (curStatus != ThresholdState::PreAlarm) return;
  thre->SetCurStatus(ThresholdState::Alarm);
  thre->SetAlarmTimerNode(NULL);
  thre->MakeEvent(true);
}

void ThresholdEventProcesss::RecoverTimeOut(void* param) {
  ThresholdEventProcesss* thre = (ThresholdEventProcesss*)param;
  ThresholdState curStatus;
  thre->GetCurStatus(curStatus);
  if (curStatus != ThresholdState::PreRecover) return;
  thre->SetCurStatus(ThresholdState::Ready);
  thre->SetRecoverTimerNode(NULL);
  thre->MakeEvent(false);
}

}  // namespace xboard
}  // namespace xbrother
