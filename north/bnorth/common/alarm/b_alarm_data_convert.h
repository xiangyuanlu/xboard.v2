#pragma once
#include <string>

// #include "b_alarm_index.h"
#include <nlohmann/json.hpp>

#include "internal/app/event/event_struct.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {

struct TelcomRule {
  std::string ruleId;         //规则id
  std::string alarmType;      //规则类型
  std::string name;           //规则名称
  std::string niceName;       //规则描述
  std::string alarmOperator;  //运算操作符
  std::string option;         //模板选型
  float threshold;            //阈值
  float hysteresis;           //未知
  int alarmLevel;             //告警等级
  int startDelay;             //延时告警时间
  int endDelay;               //延时消警时间
};

struct TelcomAlarm {
  std::string serialNo;      // SU告警序号
  std::string suId;          // SU编码
  std::string deviceId;      //设备编码
  std::string spId;          //控制点id
  std::string startTime;     //告警开始时间
  std::string endTime;       //告警结束时间
  float triggerVal;          ///触发值
  int alarmLevel;            //告警等级
  int alarmFlag;             //告警标志
  std::string alarmDesc;     //告警描述
  std::string alarmFriDesc;  //告警详细描述
};

class AlarmDataConvert {
 public:
  AlarmDataConvert();
  ~AlarmDataConvert();

 public:
  //字符串到操作符转换
  static void String2Op(const std::string &strOp, ThresholdOperator &op);
  static void Op2String(const ThresholdOperator &op, std::string &strOp);
  static void GetContraryOp(const ThresholdOperator &op, ThresholdOperator &contraryOp);

  //告警规则转换(广东电信)
  static void Resource2CTCCRule(const ResourceData &resourceData, TelcomRule &objRule);
  static void CTCCRule2Json(const TelcomRule &objRule, std::string &strRule);
  static void Resource2Json(const ResourceData &resourceData, nlohmann::json &ruleMap);
  static void Json2CTCCRule(const std::string &strRule, TelcomRule &objRule);

  //平台告警信息与第三方告警信息的转换(广东电信)
  static void Event2Alarm(const EventInfo &event, TelcomAlarm &alarm);
  static void Alarm2Event(const TelcomAlarm &alarm, EventInfo &event);
};

}  // namespace xboard
}  // namespace xbrother