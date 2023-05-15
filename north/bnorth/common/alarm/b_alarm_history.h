#pragma once
#include <string>
#include <unordered_map>

#include "b_alarm_data_convert.h"
#include "file/b_file.h"
#include "internal/app/event/event_struct.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
using HistoryMap = std::unordered_map<std::string, TelcomAlarm>;
class BAlarmHistory {
 public:
  BAlarmHistory();
  ~BAlarmHistory();

  int AddAlarm(const EventInfo &event);
  int GetAlarm(HistoryMap &historyAlarm);
  int DelAlarm(const std::string &eventId);

 private:
  bool IsOversized();

 private:
  HistoryMap m_mapActiveAlarm;
  std::shared_ptr<IBFile> m_file;
  std::string m_path;
};
}  // namespace xboard
}  // namespace xbrother