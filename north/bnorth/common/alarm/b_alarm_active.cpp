#include "b_alarm_active.h"

#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BAlarmActive::BAlarmActive() {}
BAlarmActive::~BAlarmActive() {}

int BAlarmActive::AddAlarm(const EventInfo &event) {
  TAlarm alarm;
  CovertAlarm(event, alarm);
  m_mapActiveAlarm[alarm.serialNo] = alarm;
  return SUCCESS_X;
}

int BAlarmActive::GetAlarm(ActiveMap &activeAlarm) {
  activeAlarm = m_mapActiveAlarm;
  return SUCCESS_X;
}

int BAlarmActive::DelAlarm(const std::string &serialNo, const std::string &nmAlarmID) {
  if (auto it = m_mapActiveAlarm.find(serialNo) != m_mapActiveAlarm.end()) {
    m_mapActiveAlarm.erase(serialNo);
    return SUCCESS_X;
  }
  return NOT_EXIST_ERROR;
}

std::string DeviceIDOwn2B(const std::string &ID) {
  return "";
}

TSignalMeasurementID BAlarmActive::SPIDOwn2B(const std::string &ID) {
  return {};
}

int BAlarmActive::CovertAlarm(const EventInfo &event, TAlarm &alarm) {
  alarm.serialNo = event.guid;                            //告警内部生成的唯一id
  alarm.nmAlarmID = event.ruleId;                         //规则ID即网管编号，由规则下发的时候决定
  alarm.alarmDesc = event.description;                    //告警描述
  alarm.alarmLevel = EnumLevel(event.level);              //转换成1-4级的告警，由规则下发的时候决定
  alarm.alarmTime = event.state.createtime;               //产生告警时间
  alarm.eventValue = atof(event.state.snapshot.c_str());  //触发值
  // to do 这里需要转换一下
  alarm.deviceID = /*DeviceIDOwn2B(event.resourceInfo.deviceID)*/ "";
  alarm.tsignalID = SPIDOwn2B(event.resourceId);
  alarm.alarmFlag = event.state.status == Status::Born ? EnumFlag::BEGIN : EnumFlag::END;
  alarm.alarmRemark = "";

  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother