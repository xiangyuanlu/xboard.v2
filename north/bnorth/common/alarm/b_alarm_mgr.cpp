#include "b_alarm_mgr.h"

#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "resource/resource_mgr.h"
#include "src/b_center.h"

namespace xbrother {
namespace xboard {

int BAlarmMgr::Init() {
  m_activePtr = std::make_shared<BAlarmActive>();
  m_historyPtr = std::make_shared<BAlarmHistory>();
  m_alarmRuleCount = 0;
  return SUCCESS_X;
}

int BAlarmMgr::Clear() {
  m_mapResource.clear();
  m_devices.clear();
  m_activePtr->Clear();
  m_historyPtr->Clear();
  m_alarmRuleCount = 0;
  ClearRule();
  Info("bnorth:Clear Alarm Success");
  return SUCCESS_X;
}

int BAlarmMgr::ResetResource() { return Clear(); }

bool BAlarmMgr::GetResourceData(const std::string &id, ResourceData &data) {
  auto it = m_mapResource.find(id);
  if (it != m_mapResource.end()) {
    data = it->second;
    return true;
  }
  return false;
}

int BAlarmMgr::SetResourceData(const std::string &id, const ResourceData &data) {
  m_mapResource[id] = data;
  TelcomRule ruleObj;
  AlarmDataConvert::Resource2CTCCRule(data, ruleObj);
  std::string jsonRule;
  AlarmDataConvert::CTCCRule2Json(ruleObj, jsonRule);
  return AddRule(data.resourceID, jsonRule, RULETYPE_ALARM);
}

int BAlarmMgr::GetDecivceResource(const std::string &deviceId, std::vector<ResourceData> &resources) {
  for (auto &[key, value] : m_mapResource) {
    if (value.deviceID == deviceId) {
      resources.push_back(value);
    }
  }
  return SUCCESS_X;
}

int BAlarmMgr::GetDevices(std::set<std::string> &devices) {
  devices = m_devices;
  return SUCCESS_X;
}

std::string BAlarmMgr::GetRuleRequestJson(const std::string &op, const std::string &reId, const std::string &type,
                                          const std::string &rule) {
  // param: eventApp|rule|op|reId|type
  nlohmann::json bodyJs;
  bodyJs["op"] = op;
  bodyJs["reId"] = reId;
  bodyJs["type"] = type;
  bodyJs["rule"] = rule;
  nlohmann::json js;
  js["param"] = "eventApp";
  js["url"] = "rule";
  js["requestBody"] = bodyJs.dump();
  return js.dump();
}

int BAlarmMgr::AddRule(const string &reId, string &rule, const string &type) {
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_OP_ADD, reId, type, rule);
  m_alarmRuleCount++;
  return m_lssuedAlarmRulefunc(requestJson, response);
}
int BAlarmMgr::BatchAddRule(const std::string &strRuleMap) {
  // nlohmann::json ruleMap;
  // for (auto [key, rule] : m_mapResource) {
  //   AlarmDataConvert::CTCCRule2Json(rule, ruleMap);
  // }
  std::string reId, type;
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_BATCH_ADD, reId, type, strRuleMap);
  return m_lssuedAlarmRulefunc(requestJson, response);
}

int BAlarmMgr::GetRule(const string &reId, string &rule, const string &type) {
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_OP_GET, reId, type, rule);
  return m_lssuedAlarmRulefunc(requestJson, response);
}

int BAlarmMgr::UpdateRule(const string &reId, string &rule, const string &type) {
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_OP_SET, reId, type, rule);
  return m_lssuedAlarmRulefunc(requestJson, response);
}

int BAlarmMgr::DelRule(const string &reId, const string &type) {
  // to do 需要做id转换
  std::string rule;
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_OP_DEL, reId, type, rule);
  return m_lssuedAlarmRulefunc(requestJson, response);
}

int BAlarmMgr::ClearRule() {
  std::string reId, type, rule;
  std::string requestJson;
  std::string response;
  requestJson = GetRuleRequestJson(RULE_OP_ClEAR, reId, type, rule);
  return m_lssuedAlarmRulefunc(requestJson, response);
}

int BAlarmMgr::AddActiveAlarm(const EventInfo &event) {
  m_activePtr->AddAlarm(event);
  ResourceMgr::GetInstance()->GetSpotCache()->SetSpotAlarm(event.resourceId, event.level);
  return SUCCESS_X;
}

int BAlarmMgr::GetAllActiveAlarm(ActiveMap &mapActive) {
  m_activePtr->GetAllAlarm(mapActive);
  return SUCCESS_X;
}

int BAlarmMgr::DelActiveAlarm(const std::string &eventId) {
  EventInfo event;
  m_activePtr->GetAlarm(eventId, event);
  ResourceMgr::GetInstance()->GetSpotCache()->SetSpotAlarm(event.resourceId, 0);
  return m_activePtr->DelAlarm(eventId);
}

int BAlarmMgr::AddHistoryAlarm(const EventInfo &event) {
  m_historyPtr->AddAlarm(event);
  return SUCCESS_X;
}

int BAlarmMgr::DelHistoryAlarm(const std::string &eventId) { return m_historyPtr->DelAlarm(eventId); }

}  // namespace xboard
}  // namespace xbrother