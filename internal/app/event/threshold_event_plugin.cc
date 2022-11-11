#include "internal/app/event/threshold_event_plugin.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {

int ThresholdEventPlugin::Unmarshal(const std::string& rule) {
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
int ThresholdEventPlugin::Process(const SpotValue& spot) {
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
    if (AlarmCompare(value)) {
      if (hastwinkle) {
        if (m_alrmTimer == nullptr) {
          //启动定时器
          m_alrmTimer = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
              m_valueRule.twinkleTime * 1000, AlarmTimeOut, this);
        }
        m_curState = ThresholdState::PreAlarm;
      } else {
        hasAlarm = true;
        m_curState = ThresholdState::Alarm;
      }
    }
  } else if (spotState == ThresholdState::PreAlarm) {
    //正常值则重置状态和定时器
    if (!AlarmCompare(value)) {
      m_curState = ThresholdState::Ready;
      if (m_alrmTimer != nullptr) {
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_alrmTimer);
        m_alrmTimer = nullptr;
      }
    }
  } else if (spotState == ThresholdState::Alarm) {
    if (RecoveCompare(value)) {
      if (hasContinuous) {
        if (m_recoverTimer == nullptr) {
          //启动定时器
          m_recoverTimer = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
              m_valueRule.continuousTime * 1000, RecoverTimeOut, this);
        }
        m_curState = ThresholdState::PreRecover;
      } else {
        hasRecover = true;
        m_curState = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::PreRecover) {
    if (!RecoveCompare(value)) {
      m_curState = ThresholdState::Alarm;
      if (m_recoverTimer != nullptr) {
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_recoverTimer);
        m_recoverTimer = nullptr;
      }
    }
  }

  m_lastValue = spot;
  if (!hasAlarm && !hasRecover) {
    return RETURN_PASS;
  }

  MakeEvent(hasAlarm);
  return RETURN_NEXT;
}

bool ThresholdEventPlugin::AlarmCompare(float value) {
  if (m_valueRule.op == ThresholdOperator::Gt) {
    if (value > m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == ThresholdOperator::Eq) {
    if (value == m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == ThresholdOperator::Lt) {
    if (value < m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == ThresholdOperator::Ge) {
    if (value >= m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == ThresholdOperator::Le) {
    if (value <= m_valueRule.alrmvalue)
      return true;
    else
      return false;
  }
  return false;
}

bool ThresholdEventPlugin::RecoveCompare(float value) {
  if (m_valueRule.recoverop == ThresholdOperator::Gt) {
    if (value > m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == ThresholdOperator::Eq) {
    if (value == m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == ThresholdOperator::Lt) {
    if (value < m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == ThresholdOperator::Ge) {
    if (value >= m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == ThresholdOperator::Le) {
    if (value <= m_valueRule.recovervalue)
      return true;
    else
      return false;
  }
  return false;
}

int ThresholdEventPlugin::MakeEvent(bool alarm) {
  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;
  if (alarm) {
    state.description = "ResourceStatus_Error";
    state.status = Status::Born;
  } else {
    state.description = "ResourceStatus_Recover";
    state.status = Status::Recover;
  }

  state.createtime = std::time(nullptr);
  state.snapshot = m_lastValue.value;
  state.threshold = m_valueRule.alrmvalue;

  // state.extends;
  resInfo.location = "threshold";
  resInfo.locationDisplayName = "threshold";
  resInfo.deviceType = "threshold";
  resInfo.name = "状态事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.ruleId = m_valueRule.name;
  eventInfo.resourceId = m_lastValue.resource_id;
  eventInfo.roundCycle.push_back(state);
  eventInfo.lifeCycle.push_back(state);
  eventInfo.systemType = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  // eventInfo.extends;

  if (alarm) {
    // todo
    m_AlarmeventID = strUuid;
    EventApp::GetInstance()->AddEvent(eventInfo);
    std::cout << "make threshold alarm event:" << eventInfo.guid << std::endl;
  } else {
    EventApp::GetInstance()->AddEvent(eventInfo);
    EventApp::GetInstance()->DelEvent(m_AlarmeventID);
    std::cout << "make threshold recove event:" << eventInfo.guid << std::endl;
  }
  return 0;
}

void ThresholdEventPlugin::AlarmTimeOut(void* param) {
  ThresholdEventPlugin* thre = (ThresholdEventPlugin*)param;
  thre->MakeEvent(true);
  thre->m_curState = ThresholdState::Alarm;
  if (thre->m_alrmTimer != nullptr) {
    thre->m_alrmTimer = nullptr;
  }
}

void ThresholdEventPlugin::RecoverTimeOut(void* param) {
  ThresholdEventPlugin* thre = (ThresholdEventPlugin*)param;
  thre->MakeEvent(false);
  thre->m_curState = ThresholdState::Ready;
  if (thre->m_recoverTimer != nullptr) {
    thre->m_recoverTimer = nullptr;
  }
}

}  // namespace xboard
}  // namespace xbrother
