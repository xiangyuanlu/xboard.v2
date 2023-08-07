#include "HNEP_util.h"

#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {
namespace hnep_util {

//组合两种ID：使用SignalID空格SignalNumber作为SPID
std::string CombineID(const std::string &spID, const std::string &spIndex) { return spID + ' ' + spIndex; }

std::shared_ptr<TAlarm> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo> &eventInfo) {
  auto deviceIndex = eventInfo->ruleId.find("-");
  if (deviceIndex == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return nullptr;
  }
  auto deviceID = eventInfo->ruleId.substr(0, deviceIndex);
  auto subStr = eventInfo->ruleId.substr(deviceIndex + 1);
  auto singnalIndex = eventInfo->ruleId.find("-");
  if (singnalIndex == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return nullptr;
  }
  auto signalID = subStr.substr(0, singnalIndex);
  auto signalNum = subStr.substr(singnalIndex + 1);

  auto alarmInfo = std::make_shared<TAlarm>();
  alarmInfo->AlarmDesc = eventInfo->description;
  alarmInfo->AlarmFlag = eventInfo->state.status == Status::Born ? EnumFlag::BEGIN : EnumFlag::END;
  alarmInfo->AlarmLevel = EnumLevel(eventInfo->level);
  alarmInfo->AlarmRemark = "";  //预留字段,不赋值
  alarmInfo->AlarmTime = util::GetLocalTime(eventInfo->state.createtime);
  alarmInfo->EventValue = atof(eventInfo->state.snapshot.c_str());
  alarmInfo->ID = signalID;

  alarmInfo->DeviceID = deviceID;
  alarmInfo->NMAlarmID = eventInfo->extends;  //
  alarmInfo->SerialNo = eventInfo->guid;
  alarmInfo->SignalNumber = signalNum;

  return alarmInfo;
}
}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother