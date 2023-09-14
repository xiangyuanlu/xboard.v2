#include "internal/app/event/processors/lose_event_process.h"

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int LostEventProcess::Process(const SpotValue& spot) {
  SpotValue lastVaule = m_lastValue;

  if (lastVaule.status == spot.status) return 0;

  bool errorEvent{false};
  bool reCover{false};
  EventInfo eventInfo;
  EventBaseInfo baseInfo;
  baseInfo.level = Level::Emergency;
  baseInfo.type = Type::Lost;
  baseInfo.description = spot.resource_id + ":通信中断" ;
  // 1.Resource status 由非ResourceStatus_lost变成 lost；
  //生成告警事件ResourceStatus_lost，并保存；
  if (lastVaule.status != XbrotherStatus::CommunicationError && spot.status == XbrotherStatus::CommunicationError &&
      !m_alarm) {
    errorEvent = true;
    m_alarm = true;
    baseInfo.status = Status::Born;
  }

  // 2.Resource status 由ResourceStatus_lost变成非lost&&非pause；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  if (lastVaule.status == XbrotherStatus::CommunicationError && spot.status != XbrotherStatus::CommunicationError &&
      /*spot.status != XbrotherStatus::StopCollect &*/ &m_alarm) {
    reCover = true;
    m_alarm = false;
    baseInfo.status = Status::Recover;
  }

  //没有事件则直接返回
  if (errorEvent && reCover) return RETURE_FINISH;

  AssemblyInfo::AssemblyLoseEventInfo(spot, eventInfo, baseInfo);
  //这里deviceID为空的原因是电报里面是否展示字段为0，故不产生通信中断告警，直接返回
  if (eventInfo.resourceInfo.deviceID.empty()) return RETURE_FINISH;

  m_lastValue = spot;

  if (errorEvent) {
    eventInfo.number = std::to_string(EventApp::GetInstance()->GetEventCount());
    m_bornEventInfo = eventInfo;
    EventApp::GetInstance()->AddEvent(eventInfo);
  } else if (reCover) {
    eventInfo.guid = m_bornEventInfo.guid;
    eventInfo.number = m_bornEventInfo.number;
    eventInfo.state.createtime = m_bornEventInfo.state.createtime;
    EventApp::GetInstance()->RecoveEvent(eventInfo);
  }
  return RETURE_FINISH;
}
}  // namespace xboard
}  // namespace xbrother
