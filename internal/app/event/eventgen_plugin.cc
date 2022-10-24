#include "internal/app/event/eventgen_plugin.h"

#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/guid.h"

namespace xbrother {
namespace xboard {

//静态阈值算法判断
int ThresholdEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  //非val类型（string）的直接过；
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return -1;

  if (!rules.value.enable) return -1;

  bool hasAlarm{false};
  bool hasRecover{false};
  float value = atof(spot.value.c_str());
  float alarmValue = rules.value.alrmvalue;
  float recoverValue = rules.value.recovervalue;
  if (rules.filter.enable) {
    if (value < rules.filter.min || value > rules.filter.max) return -1;
  }

  bool hastwinkle = rules.value.twinkleTime > 0;
  bool hasContinuous = rules.value.continuousTime > 0;

  ThresholdState spotState = ThresholdState::Ready;
  auto it = m_mapState.find(spot.resource_id);
  if (it != m_mapState.end()) {
    spotState = it->second;
  }

  if (spotState == ThresholdState::Ready) {
    if (rules.value.op == ">=" && value >= alarmValue) {
      if (hastwinkle) {
        //启动定时器
        auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            rules.value.twinkleTime * 1000, AlarmTimeOut, nullptr);
        m_mapState[spot.resource_id] = ThresholdState::PreAlarm;
        m_mapAlrmTimer[spot.resource_id] = node;
      } else {
        hasAlarm = true;
        m_mapState[spot.resource_id] = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::PreAlarm) {
    //正常值则重置状态和定时器
    if (rules.value.op == ">=" && value < alarmValue) {
      auto it = m_mapAlrmTimer.find(spot.resource_id);
      if (it != m_mapAlrmTimer.end()) {
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(it->second);
        m_mapAlrmTimer.erase(it);
        m_mapState[spot.resource_id] = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::Alarm) {
    if (rules.value.recoverop == ">=" && value >= recoverValue) {
      if (hasContinuous) {
        //启动定时器
        auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
            rules.value.twinkleTime * 1000, RecoverTimeOut, nullptr);
        m_mapState[spot.resource_id] = ThresholdState::PreRecover;
        m_mapRecoverTimer[spot.resource_id] = node;
      } else {
        hasRecover = true;
        m_mapState[spot.resource_id] = ThresholdState::Ready;
      }
    }
  } else if (spotState == ThresholdState::PreRecover) {
    if (rules.value.recoverop == ">=" && value < recoverValue) {
      auto it = m_mapRecoverTimer.find(spot.resource_id);
      if (it != m_mapRecoverTimer.end()) {
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(it->second);
        m_mapRecoverTimer.erase(it);
        m_mapState[spot.resource_id] = ThresholdState::Ready;
      }
    }
  }

  if (!hasAlarm && !hasRecover) {
    return 0;
  }

  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;
  if (hasAlarm) {
    state.source_display_name = "ResourceStatus_Error";
    state.description = "ResourceStatus_Error";
    state.status = Status::Born;
  } else {
    state.source_display_name = "ResourceStatus_Recover";
    state.description = "ResourceStatus_Recover";
    state.status = Status::Recover;
  }

  state.timestamp = std::time(nullptr);
  state.source = rules.filter.id;
  state.snapshot = spot.value;

  // state.extends;
  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "状态事件";

  eventInfo.guid = Guid::MakeGuid();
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
  std::cout << "make a threshold event:" << spot.resource_id << std::endl;

  if (hasAlarm) {
    // todo
    // SaveToDB();
  } else if (hasRecover) {
    // todo
    // remove old and save new
  }
  return 0;
}

void ThresholdEventPlugin::AlarmTimeOut(void* param) {}

void ThresholdEventPlugin::RecoverTimeOut(void* param) {}

//状态事件判断
int StatusEventPlaugin::Process(const SpotValue& spot, const Rules& rules) {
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
  state.source = rules.filter.id;
  state.snapshot = spot.value;

  // state.extends;
  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "状态事件";

  eventInfo.guid = Guid::MakeGuid();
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
  std::cout << "make a status event:" << spot.resource_id << std::endl;
  m_mapLastValue[spot.resource_id] = spot;

  if (errorEvent) {
    // todo
    // SaveToDB();
    EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);

  } else if (reCover) {
    // todo
    // remove old and save new
  }

  return 0;
}

int LostEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  auto it = m_mapLastValue.find(spot.resource_id);
  SpotValue lastVaule;
  if (it != m_mapLastValue.end()) {
    lastVaule = it->second;
  }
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
  state.source = rules.change.id;  //哪个ID
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "状态事件";

  eventInfo.guid = Guid::MakeGuid();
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
  m_mapLastValue[spot.resource_id] = spot;

  if (errorEvent) {
    // todo
    // SaveToDB();
  } else if (reCover) {
    // todo
    // remove old and save new
  }
  return 0;
}

int ChangeEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return 0;
  SpotValue lastVaule;
  auto it = m_mapLastValue.find(spot.resource_id);

  if (it != m_mapLastValue.end()) {
    lastVaule = it->second;
  }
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
  state.source = rules.change.id;  //哪个ID
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "变化算法";

  eventInfo.guid = Guid::MakeGuid();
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
  m_mapLastValue[spot.resource_id] = spot;
  return 0;
}
int SOEEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  return 0;
}

}  // namespace xboard
}  // namespace xbrother
