#pragma once
#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

#include "b_alarm_active.h"
#include "b_alarm_data_convert.h"
#include "b_alarm_history.h"
#include "internal/app/event/event_struct.h"
#include "resource/resource_mgr.h"
#include "src/b_conf.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {

// using LssuedAlarmRuleFunc =
//     std::function<int(const std::string &, std::string &, const std::string &, const std::string &)>;
using LssuedAlarmRuleFunc = std::function<int(const std::string &requestJson, std::string &response)>;

class BAlarmMgr {
 public:
  BAlarmMgr(const AlarmConf &alarmConf);
  ~BAlarmMgr();

  void SetLssuedAlarmRuleFunc(LssuedAlarmRuleFunc callbackFunc) { m_lssuedAlarmRulefunc = callbackFunc; }

  int Init();

  int AddRule(const string &reId, string &rule, const string &type);  //添加规则

  int GetRule(const string &reId, string &rule, const string &type);  //获取规则

  int UpdateRule(const string &reId, string &rule, const string &type);  //更新规则

  int DelRule(const string &reId, const string &type);  //删除规则
  int ClearRule();                                      //删除所有规则

  int AddActiveAlarm(const EventInfo &event);  //添加一个活动告警

  int GetAllActiveAlarm(ActiveMap &mapActive);  //获取所有的当前活动告警

  int DelActiveAlarm(const std::string &eventId);  //删除一个活动告警

  int AddHistoryAlarm(const EventInfo &event);  //添加一个历史告警

  int DelHistoryAlarm(const std::string &eventId);  //删除一个历史告警

  bool GetResourceData(const std::string &id, ResourceData &data);  //获取一个测点的资源信息

  int SetResourceData(const std::string &id, const ResourceData &data);

  int GetDecivceResource(const std::string &deviceId, std::vector<ResourceData> &resources);  //获取一个设备的资源信息

  int GetDevices(std::set<std::string> &devices);

  void AddResourceData(const std::string &id, const ResourceData &data) { m_mapResource[id] = data; }

  void AddDevices(const std::string &device) { m_devices.insert(device); }

  int Clear();

  int ResetResource();

  // bool AddNotUpLoad(const EventInfo &eventInfo);
  // bool DelNotUpLoad(const std::string &eventId);
  // bool GetNotUpLoad(std::vector<EventInfo> &events, int count);
  // bool HasSendFailedAlarm();
  int GetAlarmRuleCount() { return m_alarmRuleCount; }

  bool PuchUnreported(const EventInfo &eventInfo);
  bool PopUnreported();
  EventInfo FrontUnreported();

 private:
  std::string GetRuleRequestJson(const std::string &op, const std::string &reId, const std::string &type,
                                 const std::string &rule);

  void RemoveOutCount();
  void RemoveOutTime();

  bool IsExpired(int64_t time);

 private:
  std::shared_ptr<BAlarmActive> m_activePtr;    //活跃告警
  std::shared_ptr<BAlarmHistory> m_historyPtr;  //历史告警
  // std::unordered_map<std::string, EventInfo> m_notUpLoad;  //未上报的告警
  std::queue<EventInfo> m_queueUnreported;  //未上报告警队列
  LssuedAlarmRuleFunc m_lssuedAlarmRulefunc;

  std::unordered_map<std::string, ResourceData> m_mapResource;
  std::set<std::string> m_devices;
  int m_alarmRuleCount;
  AlarmConf m_alarmConf;
};
}  // namespace xboard
}  // namespace xbrother