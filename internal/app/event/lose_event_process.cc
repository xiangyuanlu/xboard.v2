#include "internal/app/event/lose_event_process.h"

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/app/event/sole.hpp"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int LostEventProcess::Process(const SpotValue& spot) {
  SpotValue lastVaule = m_lastValue;

  if (lastVaule.status == spot.status) return 0;

  bool errorEvent{false};
  bool reCover{false};
  EventInfo eventInfo;
  // 1.Resource status 由非ResourceStatus_lost变成 lost；
  //生成告警事件ResourceStatus_lost，并保存；
  if (lastVaule.status != XbrotherStatus::CommunicationError &&
      spot.status == XbrotherStatus::CommunicationError && !m_alarm) {
    errorEvent = true;
    m_alarm = true;
  }

  // 2.Resource status 由ResourceStatus_lost变成非lost&&非pause；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  if (lastVaule.status == XbrotherStatus::CommunicationError &&
      spot.status != XbrotherStatus::CommunicationError &&
      spot.status != XbrotherStatus::StopCollect && m_alarm) {
    reCover = true;
    m_alarm = false;
  }
  EventBaseInfo baseInfo;
  baseInfo.level = Level::Emergency;
  baseInfo.type = Type::Fault;
  baseInfo.status = Status::Born;
  AssemblyInfo::AssemblyLoseEventInfo(spot, eventInfo, baseInfo);

  //没有事件则直接返回
  if (errorEvent && reCover) return 0;

  m_lastValue = spot;

  if (errorEvent) {
    m_eventID = eventInfo.guid;
    EventApp::GetInstance()->AddEvent(eventInfo);
    Info("make lose event:{},{}", eventInfo.guid, spot.resource_id);
  } else if (reCover) {
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
    Info("recover lose event:{},{}", eventInfo.guid, spot.resource_id);
  }
  return 0;
}
}  // namespace xboard
}  // namespace xbrother
