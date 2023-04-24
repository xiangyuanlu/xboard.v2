#pragma once
#include <string>
#include <unordered_map>

#include "../file/b_file.h"
#include "../foundation/b_define.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
using HistoryMap = std::unordered_map<std::string, TAlarm>;
class BAlarmHistory {
 public:
  BAlarmHistory();
  ~BAlarmHistory();

  int AddAlarm(const EventInfo &event);
  int GetAlarm(HistoryMap &historyAlarm);
  int DelAlarm(const std::string &serialNo, const std::string &nmAlarmID);

 private:
  bool IsOversized();

 private:
  HistoryMap m_mapActiveAlarm;
  std::shared_ptr<IBFile> m_file;
  std::string m_path;
};
}  // namespace xboard
}  // namespace xbrother