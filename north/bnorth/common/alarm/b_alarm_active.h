#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "b_alarm_data_convert.h"
#include "internal/app/event/event_struct.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
using ActiveMap = std::unordered_map<std::string, EventInfo>;
using StatusMap = std::unordered_map<std::string, int>;
class BAlarmActive {
 public:
  BAlarmActive();
  ~BAlarmActive();

  int AddAlarm(const EventInfo &event);
  int GetAlarm(const std::string &eventId, EventInfo &event);
  int GetAllAlarm(ActiveMap &activeAlarm);
  int DelAlarm(const std::string &eventId);

  int Clear();

 private:
  ActiveMap m_mapActiveAlarm;
};
}  // namespace xboard
}  // namespace xbrother