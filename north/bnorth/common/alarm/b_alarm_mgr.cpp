#include "b_alarm_mgr.h"

#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"
namespace xbrother {
namespace xboard {
BAlarmMgr::BAlarmMgr() {
  m_activePtr = std::make_shared<BAlarmActive>();
  m_historyPtr = std::make_shared<BAlarmHistory>();
}
BAlarmMgr::~BAlarmMgr() {}

int BAlarmMgr::SetAlarmRule(const AlarmRuleMap &alarmRules, SPIDList &successList, SPIDList &failList) {
  m_mapAlarmRules = alarmRules;
  for (auto &rulesMap : alarmRules) {
    auto rules = rulesMap.second;
    std::vector<JSRule> platformRule;
    std::string strReid;
    for (auto &rule : rules) {
      ConvertAlarm(rule, platformRule);
      strReid = B2Own(rule.tsignalID);
      if (strReid.empty()) {
        failList.push_back(rule.tsignalID);
        continue;
      }
      m_mapCovertRules[strReid] = platformRule;
      successList.push_back(rule.tsignalID);
    }
  }

  return SUCCESS_X;
}

int BAlarmMgr::GetAlarmRule(AlarmRuleMap &alarmRules) {
  alarmRules = m_mapAlarmRules;
  return SUCCESS_X;
}

int BAlarmMgr::ConvertAlarm(const TThreshold &bRule, std::vector<JSRule> &platformRule) {
  //     {
  //     "ruleMap": [{
  //             "reid": "0_1_1",
  //             "rule": [{
  //                     "name": "5",
  //                     "type": "ThresholdRule",
  //                     "payload": "{\"name\":\"5\",\"display_name\":\"阈值算法\",\"level\":2,\"content_tpl\":\"温度过高\",\"trigger_operator\":4,
  //                     \"trigger_threshold\":0,\"trigger_time\":5,\"recover_operator\":4,\"recover_threshold\":0,\"recover_time\":5}",
  //                     "display_name": "温度超29℃越上限告警",
  //                     "description": "这是一个用来测试的阈值算法",
  //                     "create_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "update_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "delete_time": {}
  //                 }
  //             ]
  //         }
  //     ]
  // }
  //静态阈值算法
  JSRule thresholdRule;
  thresholdRule.name = bRule.nmAlarmID;
  thresholdRule.type = "ThresholdRule";
  thresholdRule.displayName = bRule.nmAlarmID;
  thresholdRule.description = bRule.nmAlarmID;
  thresholdRule.createTime = 0;
  thresholdRule.deleteTime = 0;
  thresholdRule.updateTime = 0;
  nlohmann::json thresholdPayload;
  thresholdPayload["name"] = bRule.nmAlarmID;
  thresholdPayload["display_name"] = "阈值算法";
  thresholdPayload["level"] = bRule.alarmLevel;  //告警等级
  thresholdPayload["content_tpt"] = "";
  thresholdPayload["trigger_operator"] = ThresholdOperator::Ge;  //大于等于阈值则报警
  thresholdPayload["trigger_threshold"] = bRule.threshold;
  thresholdPayload["trigger_time"] = 0;                          //超过阈值就报警
  thresholdPayload["recover_operator"] = ThresholdOperator::Lt;  //小于阈值则恢复
  thresholdPayload["recover_threshold"] = bRule.threshold;
  thresholdPayload["recover_time"] = 0;  //低于阈值就恢复
  thresholdRule.payload = thresholdPayload.dump();
  platformRule.push_back(thresholdRule);

  //变化算法
  //{
  //     "ruleMap": [{
  //             "reid": "0_1_1",
  //             "rule": [
  //                 {
  //                     "name": "5",
  //                     "type": "ChangeRule",
  //                     "payload": "{\"name\":\"5\",\"display_name\":\"变化算法\",\"level\":5,\"content_tpl\":\"变化算法告警了\"}",
  //                     "display_name": "变化算法",
  //                     "description": "这是一个用来测试的变化算法",
  //                     "create_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "update_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "delete_time": {}
  //                 }
  //             ]
  //         }

  //     ]
  // }
  JSRule changeRule;
  changeRule.name = bRule.nmAlarmID;
  changeRule.type = "ThresholdRule";
  changeRule.displayName = bRule.nmAlarmID;
  changeRule.description = bRule.nmAlarmID;
  changeRule.createTime = 0;
  changeRule.deleteTime = 0;
  changeRule.updateTime = 0;
  nlohmann::json changePayload;
  changePayload["name"] = bRule.nmAlarmID;
  changePayload["display_name"] = "有效性算法";
  changePayload["level"] = bRule.alarmLevel;  //告警等级
  changePayload["content_tpt"] = "";
  changeRule.payload = changePayload.dump();

  //有效性算法
  //   {
  //     "ruleMap": [{
  //             "reid": "0_1_1",
  //             "rule": [
  //                 {
  //                     "name": "5",
  //                     "type": "ValidateRule",
  //                     "payload": "{\"name\":\"5\",\"display_name\":\"有效性算法\",\"level\":3,\"content_tpl\":\"\",\"maximum\":80,\"minimum\":50,\"filter_type\":\"times\",\"filter_value\":1}",
  //                     "display_name": "有效性算法",
  //                     "description": "这是一个用来测试的有效性算法",
  //                     "create_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "update_time": {
  //                         "seconds": 1667811082,
  //                         "nanos": 531168800
  //                     },
  //                     "delete_time": {}
  //                 }
  //             ]
  //         }
  //     ]
  // }
  JSRule validateRule;
  validateRule.name = bRule.nmAlarmID;
  validateRule.type = "ThresholdRule";
  validateRule.displayName = bRule.nmAlarmID;
  validateRule.description = bRule.nmAlarmID;
  validateRule.createTime = 0;
  validateRule.deleteTime = 0;
  validateRule.updateTime = 0;
  nlohmann::json validatePayload;
  validatePayload["name"] = bRule.nmAlarmID;
  validatePayload["display_name"] = "有效性算法";
  validatePayload["level"] = bRule.alarmLevel;  //告警等级
  validatePayload["content_tpt"] = "";
  validatePayload["maximum"] = bRule.threshold;  //最大范围
  validatePayload["minimum"] = bRule.threshold;  //最小范围
  validatePayload["filter_type"] = "time";       //次数
  validatePayload["filter_value"] = 1;           // 1次就报警
  validateRule.payload = validatePayload.dump();
  // platformRule.push_back(validateRule);
  return SUCCESS_X;
}

std::string BAlarmMgr::B2Own(TSignalMeasurementID &ID) {
  // to do
  return "";
}

int BAlarmMgr::GetPlatformRule(CovertAlarmRuleMap &platformRule) {
  platformRule = m_mapCovertRules;
  return SUCCESS_X;
}

int BAlarmMgr::GetActiveAlarm(ActiveMap &activeAlarm) {
  m_activePtr->GetAlarm(activeAlarm);
  return SUCCESS_X;
}

int BAlarmMgr::GetHistoryAlarm(HistoryMap &historyAlarm) {
  m_historyPtr->GetAlarm(historyAlarm);
  return SUCCESS_X;
}

int BAlarmMgr::AddActiveAlarm(const EventInfo &event) {
  m_activePtr->AddAlarm(event);
  return SUCCESS_X;
}

int BAlarmMgr::DelActiveAlarm(const std::string &serialNo, const std::string &nmAlarmID) {
  return m_activePtr->DelAlarm(serialNo, nmAlarmID);
}

int BAlarmMgr::AddHistoryAlarm(const EventInfo &event) {
  m_historyPtr->AddAlarm(event);
  return SUCCESS_X;
}

int BAlarmMgr::DelHistoryAlarm(const std::string &serialNo, const std::string &nmAlarmID) {
  return m_historyPtr->DelAlarm(serialNo, nmAlarmID);
}
}  // namespace xboard
}  // namespace xbrother