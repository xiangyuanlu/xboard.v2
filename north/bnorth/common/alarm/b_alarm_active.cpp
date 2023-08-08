#include "b_alarm_active.h"

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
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

int BAlarmActive::GetAllAlarm(ActiveMap &activeAlarm) {
  Info("GetAllAlarm size:{}", m_mapActiveAlarm.size());
  activeAlarm = m_mapActiveAlarm;
  return SUCCESS_X;
}

int BAlarmActive::GetAlarm(const std::string &eventId, EventInfo &event) {
  auto it = m_mapActiveAlarm.find(eventId);
  if (it != m_mapActiveAlarm.end()) {
    event = it->second;
    return SUCCESS_X;
  }
  return NOT_EXIST_ERROR;
}

int BAlarmActive::DelAlarm(const std::string &eventId) {
  auto it = m_mapActiveAlarm.find(eventId);
  if (it != m_mapActiveAlarm.end()) {
    m_mapActiveAlarm.erase(it);
    return SUCCESS_X;
  }
  return NOT_EXIST_ERROR;
}

int BAlarmActive::Clear() {
  m_mapActiveAlarm.clear();
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother