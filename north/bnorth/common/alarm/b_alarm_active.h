#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "../foundation/b_define.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
using ActiveMap = std::unordered_map<std::string, TAlarm>;
class BAlarmActive {
 public:
  BAlarmActive();
  ~BAlarmActive();

  int AddAlarm(const EventInfo &event);
  int GetAlarm(ActiveMap &activeAlarm);
  int DelAlarm(const std::string &serialNo, const std::string &nmAlarmID);

 private:
  int CovertAlarm(const EventInfo &event, TAlarm &alarm);
  std::string DeviceIDOwn2B(const std::string &ID);
  TSignalMeasurementID SPIDOwn2B(const std::string &ID);

 private:
  ActiveMap m_mapActiveAlarm;
};
}  // namespace xboard
}  // namespace xbrother