#include <memory>
#include <string>

#include "HNEP_message.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
namespace hnep_util {

std::string CombineID(const std::string &spID, const std::string &spIndex);

std::shared_ptr<TAlarm> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo> &eventInfo);

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother