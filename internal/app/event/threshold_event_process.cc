#include "internal/app/event/threshold_event_process.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {

int ThresholdEventProcesss::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_valueRule.enable = true;
  m_valueRule.name = ruleJS["name"].get<string>();
  m_valueRule.displayName = ruleJS["display_name"].get<string>();
  m_valueRule.content = ruleJS["content_tpl"].get<string>();
  m_valueRule.level = ruleJS["level"].get<int>();

  m_valueRule.op = ThresholdOperator(ruleJS["trigger_operator"].get<int>());
  m_valueRule.alrmvalue = ruleJS["trigger_threshold"].get<float>();
  m_valueRule.continuousTime = ruleJS["trigger_time"].get<int>();

  m_valueRule.recoverop =
      ThresholdOperator(ruleJS["recover_operator"].get<int>());
  m_valueRule.recovervalue = ruleJS["recover_threshold"].get<float>();
  m_valueRule.twinkleTime = ruleJS["recover_time"].get<int>();

  /************test***************/
  m_valueRule.enable = true;
  m_valueRule.name = "1_1_0";
  m_valueRule.displayName = "threshold";
  m_valueRule.content = "温度过高";
  m_valueRule.level = 1;

  m_valueRule.op = ThresholdOperator::Ge;
  m_valueRule.alrmvalue = 60.0f;
  m_valueRule.twinkleTime = 10;

  m_valueRule.recoverop = ThresholdOperator::Ge;
  m_valueRule.recovervalue = 30.0f;
  m_valueRule.continuousTime = 10;

  /************test***************/

  return 0;
}

//静态阈值算法判断
int ThresholdEventProcesss::Process(const SpotValue& spot) {
  //非val类型（string）的直接过；
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return -1;

  if (!m_valueRule.enable) return -1;

  bool hasAlarm{false};
  bool hasRecover{false};
  float value = atof(spot.value.c_str());

  bool hastwinkle = m_valueRule.twinkleTime > 0;
  bool hasContinuous = m_valueRule.continuousTime > 0;

  ThresholdState spotState = m_curState;

  if (spotState == ThresholdState::Ready) {
    ReadyStatus(value, hasAlarm);
  } else if (spotState == ThresholdState::PreAlarm) {
    PreAlarmStatus(value);
  } else if (spotState == ThresholdState::Alarm) {
    Alarmstatus(value, hasRecover);
  } else if (spotState == ThresholdState::PreRecover) {
    PreAlarmStatus(value);
  }

  m_lastValue = spot;
  if (!hasAlarm && !hasRecover) {
    return RETURN_PASS;
  }

  MakeEvent(hasAlarm);
  return RETURN_NEXT;
}

void ThresholdEventProcesss::ReadyStatus(float value, bool& alarm) {
  bool hastwinkle = m_valueRule.twinkleTime > 0;
  if (Compare(CompareType::AlarmCompare, value)) {
    if (hastwinkle) {
      if (m_alrmTimer == nullptr) {
        //启动定时器
        m_alrmTimer = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            m_valueRule.twinkleTime * 1000, AlarmTimeOut, this);
      }
      m_curState = ThresholdState::PreAlarm;
    } else {
      alarm = true;
      m_curState = ThresholdState::Alarm;
    }
  }
}

void ThresholdEventProcesss::PreAlarmStatus(float value) {
  if (!Compare(CompareType::AlarmCompare, value)) {
    m_curState = ThresholdState::Ready;
    if (m_alrmTimer != nullptr) {
      EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_alrmTimer);
      m_alrmTimer = nullptr;
    }
  }
}

void ThresholdEventProcesss::Alarmstatus(float value, bool& recove) {
  bool hasContinuous = m_valueRule.continuousTime > 0;
  if (Compare(CompareType::RecoveCompare, value)) {
    if (hasContinuous) {
      if (m_recoverTimer == nullptr) {
        //启动定时器
        m_recoverTimer = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            m_valueRule.continuousTime * 1000, RecoverTimeOut, this);
      }
      m_curState = ThresholdState::PreRecover;
    } else {
      recove = true;
      m_curState = ThresholdState::Ready;
    }
  }
}

void ThresholdEventProcesss::PreRecoverStatus(float value) {
  if (!Compare(CompareType::RecoveCompare, value)) {
    m_curState = ThresholdState::Alarm;
    if (m_recoverTimer != nullptr) {
      EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_recoverTimer);
      m_recoverTimer = nullptr;
    }
  }
}

bool ThresholdEventProcesss::Compare(const CompareType& type, float value) {
  ThresholdOperator curOp;
  float threshold{0.f};
  if (type == CompareType::AlarmCompare) {
    curOp = m_valueRule.recoverop;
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
  BaseRuleInfo ruleInfo;
  ruleInfo.level = m_valueRule.level;
  ruleInfo.name = m_valueRule.name;
  ruleInfo.ruleID = m_valueRule.name;
  ruleInfo.threshold = m_valueRule.alrmvalue;
  AssemblyInfo::AssemblyThresholdEventInfo(m_lastValue, eventInfo, ruleInfo);

  if (alarm) {
    // todo
    m_AlarmeventID = eventInfo.guid;
    EventApp::GetInstance()->AddEvent(eventInfo);
    std::cout << "make threshold alarm event:" << eventInfo.guid << std::endl;
  } else {
    EventApp::GetInstance()->AddEvent(eventInfo);
    EventApp::GetInstance()->DelEvent(m_AlarmeventID);
    std::cout << "make threshold recove event:" << eventInfo.guid << std::endl;
  }
  return 0;
}

void ThresholdEventProcesss::AlarmTimeOut(void* param) {
  ThresholdEventProcesss* thre = (ThresholdEventProcesss*)param;
  thre->MakeEvent(true);
  thre->m_curState = ThresholdState::Alarm;
  if (thre->m_alrmTimer != nullptr) {
    thre->m_alrmTimer = nullptr;
  }
}

void ThresholdEventProcesss::RecoverTimeOut(void* param) {
  ThresholdEventProcesss* thre = (ThresholdEventProcesss*)param;
  thre->MakeEvent(false);
  thre->m_curState = ThresholdState::Ready;
  if (thre->m_recoverTimer != nullptr) {
    thre->m_recoverTimer = nullptr;
  }
}

}  // namespace xboard
}  // namespace xbrother
