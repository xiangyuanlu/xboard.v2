#include "b_alarm_active.h"

#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BAlarmActive::BAlarmActive() {}
BAlarmActive::~BAlarmActive() {}

int BAlarmActive::AddAlarm(const EventInfo &event) {
  // TAlarm alarm;
  // CovertAlarm(event, alarm);
  m_mapActiveAlarm[event.guid] = event;
  return SUCCESS_X;
}

int BAlarmActive::GetAlarm(ActiveMap &activeAlarm) {
  activeAlarm = m_mapActiveAlarm;
  return SUCCESS_X;
}

int BAlarmActive::DelAlarm(const std::string &eventId) {
  if (auto it = m_mapActiveAlarm.find(eventId) != m_mapActiveAlarm.end()) {
    m_mapActiveAlarm.erase(eventId);
    return SUCCESS_X;
  }
  return NOT_EXIST_ERROR;
}

}  // namespace xboard
}  // namespace xbrother