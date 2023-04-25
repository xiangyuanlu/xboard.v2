#pragma once
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "../foundation/b_define.h"
#include "b_alarm_active.h"
#include "b_alarm_history.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {
using AlarmRuleMap = std::unordered_map<std::string, std::vector<TThreshold>>;
using SPIDList = std::vector<TSignalMeasurementID>;
using CovertAlarmRuleMap = std::map<std::string, std::vector<JSRule>>;

class BAlarmMgr {
 public:
  BAlarmMgr();
  ~BAlarmMgr();

  int SetAlarmRule(const AlarmRuleMap &alarmRules, SPIDList &successList, SPIDList &failList);  //设置告警规则
  int GetAlarmRule(AlarmRuleMap &alarmRules);                                                   //全量获取告警规则

  int ConvertAlarm(const TThreshold &bRule, std::vector<JSRule> &platformRule);  //告警规则转换

  std::string B2Own(TSignalMeasurementID &ID);  // B接口ID与平台ID转换

  int GetPlatformRule(CovertAlarmRuleMap &platformRule);  //获取转换过后的平台告警规则，给上层center调用区下发到eventApp

  int GetActiveAlarm(ActiveMap &activeAlarm);  //获取前活跃告警

  int GetHistoryAlarm(HistoryMap &historyAlarm);  //获取历史告警记录

  int AddActiveAlarm(const EventInfo &event);  //添加一个活动告警

  int DelActiveAlarm(const std::string &serialNo, const std::string &nmAlarmID);  //删除一个活动告警

  int AddHistoryAlarm(const EventInfo &event);  //添加一个历史告警

  int DelHistoryAlarm(const std::string &serialNo, const std::string &nmAlarmID);  //删除一个历史告警

 private:
  AlarmRuleMap m_mapAlarmRules;                 // SC下发的告警规则
  CovertAlarmRuleMap m_mapCovertRules;          //转成到平台后的告警规则
  std::shared_ptr<BAlarmActive> m_activePtr;    //活跃告警
  std::shared_ptr<BAlarmHistory> m_historyPtr;  //历史告警
};
}  // namespace xboard
}  // namespace xbrother