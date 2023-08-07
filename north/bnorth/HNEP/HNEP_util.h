#include <memory>
#include <string>

#include "HNEP_message.h"
#include "hnep_file/hnep_file_conf.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
namespace hnep_util {

//组合两种ID：使用SignalID空格SignalNumber作为SPID
template <typename T>
std::string CombineID(const std::string& strID, T numberID) {
  return strID + ' ' + std::to_string(numberID);
}
std::shared_ptr<TAlarm> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo);

bool EventInfo2SaveEventInfo(std::shared_ptr<EventInfo>& eventInfo, HEEPEventData& data);

bool RuleID2SpotInfo(const std::string& ruleID, std::string& deviceID, std::string& spID, std::string& spNum);
}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother