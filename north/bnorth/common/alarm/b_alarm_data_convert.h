#pragma once
#include <string>

// #include "b_alarm_index.h"
#include <nlohmann/json.hpp>

#include "internal/app/event/event_struct.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {

struct BAlarmRule {
  std::string ruleId;           //规则id
  std::string alarmType;        //规则类型
  std::string name;             //规则名称
  std::string desc;             //规则描述
  std::string alarmOperator;    //运算操作符
  std::string recoverOperator;  //恢复操作符
  std::string option;           //模板选型
  float alarmthreshold;         //告警阈值
  float recovethreshold;        //恢复阈值
  float hysteresis;             //未知
  int alarmLevel;               //告警等级
  int startDelay;               //延时告警时间
  int endDelay;                 //延时消警时间
};

class AlarmDataConvert {
 public:
  AlarmDataConvert() = default;
  ~AlarmDataConvert() = default;

 public:
  //字符串到操作符转换
  static void String2Op(const std::string &strOp, ThresholdOperator &op);
  static void Op2String(const ThresholdOperator &op, std::string &strOp);
  static void GetContraryOpString(const std::string &strOp, std::string &strContraryOp);
  static void GetContraryOp(const ThresholdOperator &op, ThresholdOperator &contraryOp);

  //告警规则转换
  static void Json2BAlarmRule(const std::string &strRule, BAlarmRule &objRule);
  static void BAlarmRule2Json(const BAlarmRule &objRule, std::string &strRule);          //用于但条规则
  static void BitchBAlarmRule2Json(const BAlarmRule &objRule, nlohmann::json &ruleMap);  //用于批量规则
};

//广东电信
class CTCCAlarmDataConvert {
 public:
  CTCCAlarmDataConvert() = default;
  ~CTCCAlarmDataConvert() = default;
  static void Resource2BAlarmRule(const ResourceData &resourceData, BAlarmRule &objRule);
  // static void Resource2CTCCAlarmRule(const ResourceData &resourceData, nlohmann::json &ruleMap);
};

}  // namespace xboard
}  // namespace xbrother