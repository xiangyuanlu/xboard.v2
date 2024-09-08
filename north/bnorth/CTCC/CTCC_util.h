#include <memory>

#include "CTCC_message.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
namespace ctcc_util {

//检查设备ID是否泛指所有设备（广东电信：全为9表示获取SU的所有设备）
bool CheckThridDIDRefersALL(const std::string& thridDid);

//检查SPID是否泛指所有测点（广东电信：除首位外，其余未全为9表示获取该设备的所有测点）
bool CheckSPIDRefersALL(const std::string& spid);

std::shared_ptr<TAlarmInfo> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo, const std::string& SUID);

bool EventInfo2TAlarmInfo(const EventInfo& eventInfo, const std::string& SUID, TAlarmInfo& result);

std::string AlarmLevel2String(int level);

}  // namespace ctcc_util
}  // namespace xboard
// namespace ctcc_util
}  // namespace xbrother