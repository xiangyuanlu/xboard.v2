#include "internal/app/event/eventgen_plugin.h"

#include "internal/app/event/guid.h"

namespace xbrother {
namespace xboard {

//静态阈值算法判断
int ThresholdEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  /*auto thresholdRule = rules.value;
  int vauleInt = atoi(spot.value);
  bool hasEvent{false};
  if (value == string) {
    hasEvent = false;
  }
  ValueStatus status = getCurStatus();
  //正常状态判断是否有告警
  if (status == Normal) {
    if (rule.op == ">=" && vauleInt >= thresholdRule) {
      if (rule.twinkleTime <= 0) {
        hasEvent = true;
        setCurStatus(Alarm);

      } else {
        //创建持续超限定时器
        Node = AddTimer(rule.twinkleTime, AlrmEventCallback, NULL);
      }
    } else {
      if (rule.twinkleTime <= 0) {
      } else {
        //销毁定时器，重置
        DeleteTimer(Node);
      }
    }*/
  return 0;
}

//状态事件判断
int StatusEventPlaugin::Process(const SpotValue& spot, const Rules& rules) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；
  if (valueType == "string") return 0;

  // 2.Resource status 由非ResourceStatus_error 变成 error；
  //生成告警事件ResourceStatus_error，并保存；

  // 3.Resource status 由ResourceStatus_error 变成 非error；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  State state;
  state.status = Status::Born;
  state.timestamp = std::time(nullptr);
  state.source = rules.filter.id;
  state.source_display_name = "ResourceStatus_Error";
  state.snapshot = spot.value;
  state.description = "ResourceStatus_Error";
  // state.extends;
  ResourceInfo resInfo;
  resInfo.location = "";
  resInfo.location_display_name = "";
  resInfo.device_type = "";
  resInfo.name = "状态事件";
  EventInfo eventInfo;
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

  return 0;
}

int LostEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  auto it = m_mapLastValue.find(spot.resource_id);
  SpotValue lastVaule;
  if (it != m_mapLastValue.end()) {
    lastVaule = it->second;
  }
  if (lastVaule.status == spot.status) return 0;

  bool saveEven{false};
  bool reSet{false};
  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;
  // 1.Resource status 由非ResourceStatus_lost变成 lost；
  //生成告警事件ResourceStatus_lost，并保存；
  if (lastVaule.status != XbrotherStatus::CommunicationError &&
      spot.status == XbrotherStatus::CommunicationError) {
    saveEven = true;
    state.status = Status::Born;
    state.source_display_name = "ResourceStatus_Lost";
    state.description = "ResourceStatus_Lost";
  }

  // 2.Resource status 由ResourceStatus_lost变成非lost&&非pause；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  if (lastVaule.status == XbrotherStatus::CommunicationError &&
      lastVaule.status != XbrotherStatus::StopCollect) {
    reSet = true;
    state.status = Status::Recover;
    state.source_display_name = "ResourceStatus_ready";
    state.description = "ResourceStatus_ready";
  }
  //没有事件则直接返回
  if (saveEven && reSet) return 0;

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

  if (saveEven) {
    // todo
    // SaveToDB();
  } else if (reSet) {
    // todo
    // remove old and save new
  }
  return 0;
}

int ChangeEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  return 0;
}
int SOEEventPlugin::Process(const SpotValue& spot, const Rules& rules) {
  return 0;
}

}  // namespace xboard
}  // namespace xbrother
