#include "b_alarm_history.h"

#include <fstream>
#include <iomanip>

#include "file/b_file_csv.h"
#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {
BAlarmHistory::BAlarmHistory() {}
BAlarmHistory::~BAlarmHistory() {}

int BAlarmHistory::Clear() {
  m_mapHistoryAlarm.clear();
  return SUCCESS_X;
}

int BAlarmHistory::AddAlarm(const EventInfo &event) {
  m_mapHistoryAlarm[event.guid] = event;
  return SUCCESS_X;
}

int BAlarmHistory::GetAlarm(HistoryMap &historyAlarm) {
  historyAlarm = m_mapHistoryAlarm;
  return SUCCESS_X;
}
int BAlarmHistory::DelAlarm(const std::string &eventId) {
  auto it = m_mapHistoryAlarm.find(eventId);
  if (it != m_mapHistoryAlarm.end()) {
    m_mapHistoryAlarm.erase(it);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother