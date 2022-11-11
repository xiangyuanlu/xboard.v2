#include "internal/app/event/lose_event_plugin.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {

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
      spot.status == XbrotherStatus::CommunicationError && !m_alarm) {
    errorEvent = true;
    state.status = Status::Born;
    state.description = "ResourceStatus_Lost";
    m_alarm = true;
  }

  // 2.Resource status 由ResourceStatus_lost变成非lost&&非pause；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  if (lastVaule.status == XbrotherStatus::CommunicationError &&
      spot.status != XbrotherStatus::CommunicationError &&
      spot.status != XbrotherStatus::StopCollect && m_alarm) {
    reCover = true;
    state.status = Status::Recover;
    state.description = "ResourceStatus_ready";
    m_alarm = false;
  }
  //没有事件则直接返回
  if (errorEvent && reCover) return 0;

  state.createtime = std::time(nullptr);
  state.snapshot = spot.value;
  // state.extends;

  resInfo.location = "Lose";
  resInfo.locationDisplayName = "丢失事件";
  resInfo.deviceType = "au02";
  resInfo.name = "丢失事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.ruleId = "0";
  eventInfo.resourceId = spot.resource_id;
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

  m_lastValue = spot;

  if (errorEvent) {
    m_eventID = strUuid;
    std::cout << "make a lost event:" << strUuid << "," << eventInfo.resourceId
              << std::endl;
    EventApp::GetInstance()->AddEvent(eventInfo);
  } else if (reCover) {
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
    std::cout << "recover a lost event----:" << strUuid << ","
              << eventInfo.resourceId << std::endl;
  }
  return 0;
}
}  // namespace xboard
}  // namespace xbrother
