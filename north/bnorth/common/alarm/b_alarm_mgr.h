#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "b_alarm_active.h"
#include "b_alarm_data_convert.h"
#include "b_alarm_history.h"
#include "internal/app/event/event_struct.h"
#include "resource/resource_mgr.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {

using LssuedAlarmRuleFunc =
    std::function<int(const std::string &, std::string &, const std::string &, const std::string &)>;

struct RecoureData {
  std::string deviceID;
  std::string SPID;
  std::string SPName;
  std::string SpNiceName;
  std::string resourceID;
  std::string operators;
  std::string optionID;
  std::string alarmLevel;
  std::string alarmThreshold;
  std::string startDelay;
  std::string endDelay;
  std::string period;
  std::string absoluteVal;
  std::string relativeVal;
  std::string hysteresis;
};

class BAlarmMgr {
 public:
  BAlarmMgr();
  ~BAlarmMgr();

  void SetLssuedAlarmRuleFunc(LssuedAlarmRuleFunc callbackFunc) { m_lssuedAlarmRulefunc = callbackFunc; }

  int Init();

  int AddRule(const string &reId, string &rule, const string &type);  //添加规则

  int GetRule(const string &reId, string &rule, const string &type);  //获取规则

  int UpdateRule(const string &reId, string &rule, const string &type);  //更新规则

  int DelRule(const string &reId, const string &type);  //删除规则

  int AddActiveAlarm(const EventInfo &event);  //添加一个活动告警

  int GetAllActiveAlarm(ActiveMap &mapActive);  //获取所有的当前活动告警

  int DelActiveAlarm(const std::string &eventId);  //删除一个活动告警

  int AddHistoryAlarm(const EventInfo &event);  //添加一个历史告警

  int DelHistoryAlarm(const std::string &eventId);  //删除一个历史告警

 private:
  int ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots);

 private:
  std::shared_ptr<BAlarmActive> m_activePtr;    //活跃告警
  std::shared_ptr<BAlarmHistory> m_historyPtr;  //历史告警
  LssuedAlarmRuleFunc m_lssuedAlarmRulefunc;

  std::unordered_map<std::string, RecoureData> m_mapResoure;
};
}  // namespace xboard
}  // namespace xbrother