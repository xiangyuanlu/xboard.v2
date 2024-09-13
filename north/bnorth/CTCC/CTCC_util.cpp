#include "CTCC_util.h"

#include "pkg/util/system/system.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {
namespace ctcc_util {

bool CheckThridDIDRefersALL(const std::string& thridDid) {
  auto pos = thridDid.begin();
  while (pos != thridDid.end()) {
    if ('9' != *pos) {
      return false;
    }
    pos++;
  }
  return true;
}

bool CheckSPIDRefersALL(const std::string& spid) {
  if (spid.size() < 2) return false;
  auto pos = spid.begin() + 1;
  while (pos != spid.end()) {
    if ('9' != *pos) {
      return false;
    }
    pos++;
  }
  return true;
}

std::shared_ptr<TAlarmInfo> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo, const std::string& SUID) {
  auto index = eventInfo->ruleId.find("-");
  if (index == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return nullptr;
  }
  auto alarmInfo = std::make_shared<TAlarmInfo>();
  alarmInfo->DeviceID = eventInfo->ruleId.substr(0, index);
  alarmInfo->SPID = eventInfo->ruleId.substr(index + 1);

  alarmInfo->SUID = SUID;
  alarmInfo->SerialNo = bnorth_util::PaddingLeftZeros(eventInfo->number, 10);
  alarmInfo->StartTime = util::GetLocalTime(eventInfo->state.createtime);
  alarmInfo->EndTime = util::GetLocalTime(eventInfo->state.recovetime);
  alarmInfo->TriggerVal = atof(eventInfo->state.snapshot.c_str());
  // alarmInfo->AlarmLevel = EnumAlarmLevel(eventInfo->level);
  alarmInfo->AlarmLevel = AlarmLevel2String(eventInfo->level);
  if (eventInfo->state.status == Status::Born) {
    // alarmInfo->AlarmFlag = EnumFlag::BEGIN;
    alarmInfo->AlarmFlag = "BEGIN";
    alarmInfo->localID = eventInfo->guid + "0";
  } else {
    // alarmInfo->AlarmFlag = EnumFlag::END;
    alarmInfo->AlarmFlag = "END";
    alarmInfo->localID = eventInfo->guid + "1";
  }
  alarmInfo->AlarmFriDesc = eventInfo->description;
  alarmInfo->AlarmDesc = eventInfo->description + "(" + eventInfo->state.snapshot + ")";
  return alarmInfo;
}

bool EventInfo2TAlarmInfo(const EventInfo& eventInfo, const std::string& SUID, TAlarmInfo& result) {
  auto index = eventInfo.ruleId.find("-");
  if (index == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return false;
  }
  result.DeviceID = eventInfo.ruleId.substr(0, index);
  result.SPID = eventInfo.ruleId.substr(index + 1);

  result.SUID = SUID;
  result.SerialNo = bnorth_util::PaddingLeftZeros(eventInfo.number, 10);
  result.StartTime = util::GetLocalTime(eventInfo.state.createtime);
  result.EndTime = util::GetLocalTime(eventInfo.state.recovetime);
  result.TriggerVal = atof(eventInfo.state.snapshot.c_str());
  // result.AlarmLevel = EnumAlarmLevel(eventInfo.level);
  result.AlarmLevel = AlarmLevel2String(eventInfo.level);
  if (eventInfo.state.status == Status::Born) {
    // result.AlarmFlag = EnumFlag::BEGIN;
    result.AlarmFlag = "BEGIN";
    result.localID = eventInfo.guid + "0";
  } else {
    // result.AlarmFlag = EnumFlag::END;
    result.AlarmFlag = "END";
    result.localID = eventInfo.guid + "1";
  }
  result.AlarmFriDesc = eventInfo.description;
  result.AlarmDesc = eventInfo.description + "(" + eventInfo.state.snapshot + ")";
  return true;
}

std::string AlarmLevel2String(int level) {
  std::string strLevel = "NOALARM";
  if (level == 0) {
    strLevel = "NOALARM";
  } else if (level == 1) {
    strLevel = "CRITICAL";
  } else if (level == 2) {
    strLevel = "MAJOR";
  } else if (level == 3) {
    strLevel = "MINOR";
  } else if (level == 4) {
    strLevel = "HINT";
  }
  return strLevel;
}

}  // namespace ctcc_util
}  // namespace xboard
}  // namespace xbrother