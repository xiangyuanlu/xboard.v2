#include "internal/app/event/eventgen_plugin.h"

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

  m_valueRule.op = ruleJS["trigger_operator"].get<int>();
  m_valueRule.alrmvalue = ruleJS["trigger_threshold"].get<float>();
  m_valueRule.continuousTime = ruleJS["trigger_time"].get<int>();

  m_valueRule.recoverop = ruleJS["recover_operator"].get<int>();
  m_valueRule.recovervalue = ruleJS["recover_threshold"].get<float>();
  m_valueRule.twinkleTime = ruleJS["recover_time"].get<int>();

  // m_valueRule.suggestion = ruleJS["suggestion"].get<string>();
  // m_valueRule.label = ruleJS["label"].get<string>();
  // m_valueRule.type = ruleJS["type"].get<string>();
  // m_valueRule.code = ruleJS["code"].get<string>();
  // m_valueRule.alarmType = ruleJS["alarm_type"].get<string>();
  // m_valueRule.onoff = ruleJS["onoff"].get<bool>();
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
  float alarmValue = m_valueRule.alrmvalue;
  float recoverValue = m_valueRule.recovervalue;

  bool hastwinkle = m_valueRule.twinkleTime > 0;
  bool hasContinuous = m_valueRule.continuousTime > 0;

  ThresholdState spotState = m_curState;

  if (spotState == ThresholdState::Ready) {
    if (AlarmCompare(value)) {
      if (hastwinkle && m_alrmTimer == nullptr) {
        //启动定时器
        auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            m_valueRule.twinkleTime * 1000, AlarmTimeOut, this);
        m_curState = ThresholdState::PreAlarm;
        m_alrmTimer = node;
      } else {
        hasAlarm = true;
        m_curState = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::PreAlarm) {
    //正常值则重置状态和定时器
    if (AlarmCompare(value)) {
      if (m_alrmTimer != NULL)
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_alrmTimer);
      m_curState = ThresholdState::Ready;
    }
  } else if (spotState == ThresholdState::Alarm) {
    if (RecoveCompare(value)) {
      if (hasContinuous && m_recoverTimer == nullptr) {
        //启动定时器
        auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            m_valueRule.twinkleTime * 1000, RecoverTimeOut, this);
        m_curState = ThresholdState::PreRecover;
        m_recoverTimer = node;
      } else {
        hasRecover = true;
        m_curState = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::PreRecover) {
    if (RecoveCompare(value)) {
      if (m_recoverTimer != NULL)
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_recoverTimer);
      m_curState = ThresholdState::Ready;
    }
  }

  m_lastValue = spot;
  if (!hasAlarm && !hasRecover) {
    return RETURN_PASS;
  }

  MakeEvent(hasAlarm);
  return RETURN_NEXT;
}

bool ThresholdEventPlugin::AlarmCompare(int value) {
  if (m_valueRule.op == ">=") {
    if (value >= m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == "<=") {
    if (value <= m_valueRule.alrmvalue)
      return true;
    else
      return false;
  } else if (m_valueRule.op == "==") {
    if (value == m_valueRule.alrmvalue)
      return true;
    else
      return false;
  }
  return false;
}

bool ThresholdEventPlugin::RecoveCompare(int value) {
  if (m_valueRule.recoverop == ">=") {
    if (value >= m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == "<=") {
    if (value <= m_valueRule.recovervalue)
      return true;
    else
      return false;
  } else if (m_valueRule.recoverop == "==") {
    if (value == m_valueRule.recovervalue)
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
    state.source_display_name = "ResourceStatus_Error";
    state.description = "ResourceStatus_Error";
    state.status = Status::Born;
  } else {
    state.source_display_name = "ResourceStatus_Recover";
    state.description = "ResourceStatus_Recover";
    state.status = Status::Recover;
  }

  state.timestamp = std::time(nullptr);
  state.source = m_valueRule.name;
  state.snapshot = m_lastValue.value;

  // state.extends;
  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "状态事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.rule_id = m_valueRule.name;
  eventInfo.resource_id = m_lastValue.resource_id;
  eventInfo.round_cycle.push_back(state);
  eventInfo.life_cycle.push_back(state);
  eventInfo.system_type = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.sub_category = SubCategory::RecoverableAlarm;
  eventInfo.produce_reason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  eventInfo.processor = "";
  // eventInfo.extends;
  std::cout << "make a threshold event:" << m_lastValue.resource_id
            << std::endl;

  if (alarm) {
    // todo
    m_AlarmeventID = strUuid;
    EventApp::GetInstance()->AddEvent(eventInfo);
  } else {
    EventApp::GetInstance()->AddEvent(eventInfo);
    EventApp::GetInstance()->DelEvent(m_AlarmeventID);
  }
}

void ThresholdEventPlugin::AlarmTimeOut(void* param) {
  ThresholdEventPlugin* thre = (ThresholdEventPlugin*)param;
  thre->m_alrmTimer = nullptr;
  thre->MakeEvent(true);
}

void ThresholdEventPlugin::RecoverTimeOut(void* param) {
  ThresholdEventPlugin* thre = (ThresholdEventPlugin*)param;
  thre->m_recoverTimer = nullptr;
  thre->MakeEvent(false);
}

//状态事件判断
int StatusEventPlaugin::Process(const SpotValue& spot) {
  //  1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  // auto valueType =
  //     EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // if (valueType == "string") return 0;

  bool reCover{false};
  bool errorEvent{false};
  // 2.Resource status 由非ResourceStatus_error 变成 error；
  //生成告警事件ResourceStatus_error，并保存；
  // 3.Resource status 由ResourceStatus_error 变成 非error；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;
  if (spot.reserve1 == StatusEvenState::ResourceStatus_error) {
    state.source_display_name = "ResourceStatus_Error";
    state.description = "ResourceStatus_Error";
    state.status = Status::Born;
    errorEvent = true;
  } else {
    state.source_display_name = "ResourceStatus_Recover";
    state.description = "ResourceStatus_Recover";
    state.status = Status::Recover;
    reCover = true;
  }

  state.timestamp = std::time(nullptr);
  state.source = m_filterRule.name;
  state.snapshot = spot.value;

  // state.extends;
  resInfo.location = "Status";
  resInfo.location_display_name = "状态事件";
  resInfo.device_type = "";
  resInfo.name = "状态事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.rule_id = m_filterRule.name;
  eventInfo.resource_id = spot.resource_id;
  eventInfo.round_cycle.push_back(state);
  eventInfo.life_cycle.push_back(state);
  eventInfo.system_type = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.sub_category = SubCategory::RecoverableAlarm;
  eventInfo.produce_reason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  eventInfo.processor = "";
  // eventInfo.extends;
  std::cout << "make a status event:" << strUuid << std::endl;
  m_mapLastValue = spot;

  if (errorEvent) {
    // todo
    m_eventID = strUuid;
    EventApp::GetInstance()->AddEvent(eventInfo);

  } else if (reCover) {
    // todo
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
  }

  return 0;
}

int LostEventPlugin::Process(const SpotValue& spot) {
  SpotValue lastVaule = m_lastValue;

  if (lastVaule.status == spot.status) return 0;

  bool errorEvent{false};
  bool reCover{false};
  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;
  // 1.Resource status 由非ResourceStatus_lost变成 lost；
  //生成告警事件ResourceStatus_lost，并保存；
  if (lastVaule.status != XbrotherStatus::CommunicationError &&
      spot.status == XbrotherStatus::CommunicationError) {
    errorEvent = true;
    state.status = Status::Born;
    state.source_display_name = "ResourceStatus_Lost";
    state.description = "ResourceStatus_Lost";
  }

  // 2.Resource status 由ResourceStatus_lost变成非lost&&非pause；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  if (lastVaule.status == XbrotherStatus::CommunicationError &&
      lastVaule.status != XbrotherStatus::StopCollect) {
    reCover = true;
    state.status = Status::Recover;
    state.source_display_name = "ResourceStatus_ready";
    state.description = "ResourceStatus_ready";
  }
  //没有事件则直接返回
  if (errorEvent && reCover) return 0;

  state.timestamp = std::time(nullptr);
  state.source = 1;  //哪个ID
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "Lose";
  resInfo.location_display_name = "丢失事件";
  resInfo.device_type = "";
  resInfo.name = "丢失事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.rule_id = "0";
  eventInfo.resource_id = spot.resource_id;
  eventInfo.round_cycle.push_back(state);
  eventInfo.life_cycle.push_back(state);
  eventInfo.system_type = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.sub_category = SubCategory::RecoverableAlarm;
  eventInfo.produce_reason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  eventInfo.processor = "";
  // eventInfo.extends;
  std::cout << "make a lost event:" << spot.resource_id << std::endl;
  m_lastValue = spot;

  if (errorEvent) {
    // todo
    // SaveToDB();
    m_eventID = strUuid;
    // EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);
    EventApp::GetInstance()->AddEvent(eventInfo);

  } else if (reCover) {
    // todo
    // remove old and save new
    // EventOptionDBHelper::GetInstance()->GetOptionDB()->DeleteEvent(m_eventID);
    // EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
  }
  return 0;
}

int ChangeEventPlugin::Process(const SpotValue& spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return 0;
  SpotValue lastVaule = m_lastValue;
  if (lastVaule.value == spot.value) {
    return -1;
  }

  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;

  state.status = Status::Born;
  state.source_display_name = "change";
  state.description = "change";
  state.timestamp = std::time(nullptr);
  state.source = m_changeRule.name;  //哪个ID
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "Change";
  resInfo.location_display_name = "变化算法";
  resInfo.device_type = "";
  resInfo.name = "变化算法";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.rule_id = m_changeRule.name;
  eventInfo.resource_id = spot.resource_id;
  eventInfo.round_cycle.push_back(state);
  eventInfo.life_cycle.push_back(state);
  eventInfo.system_type = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.sub_category = SubCategory::RecoverableAlarm;
  eventInfo.produce_reason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  eventInfo.processor = "";
  // eventInfo.extends;
  std::cout << "make a change event:" << spot.resource_id << std::endl;
  m_lastValue = spot;
  // EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);
  EventApp::GetInstance()->AddEvent(eventInfo);
  return 0;
}
int ChangeEventPlugin::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_changeRule.enable = true;
  m_changeRule.name = ruleJS["name"].get<string>();
  m_changeRule.displayName = ruleJS["display_name"].get<string>();
  m_changeRule.content = ruleJS["content_tpl"].get<string>();
  m_changeRule.level = ruleJS["level"].get<int>();
}
int SOEEventPlugin::Process(const SpotValue& spot) { return 0; }

}  // namespace xboard
}  // namespace xbrother
