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

int BAlarmMgr::AddRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, "Add");
}

int BAlarmMgr::GetRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, "Add");
}

int BAlarmMgr::UpdateRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, "Add");
}

int BAlarmMgr::DelRule(const string &reId, const string &type) {
  // to do 需要做id转换
  std::string rule;
  return m_lssuedAlarmRulefunc(reId, rule, type, "Add");
}

int BAlarmMgr::AddActiveAlarm(const EventInfo &event) {
  m_activePtr->AddAlarm(event);
  return SUCCESS_X;
}
int BAlarmMgr::GetAllActiveAlarm(ActiveMap &mapActive) {
  m_activePtr->GetAlarm(mapActive);
  return SUCCESS_X;
}

int BAlarmMgr::DelActiveAlarm(const std::string &eventId) { return m_activePtr->DelAlarm(eventId); }

int BAlarmMgr::AddHistoryAlarm(const EventInfo &event) {
  m_historyPtr->AddAlarm(event);
  return SUCCESS_X;
}

int BAlarmMgr::DelHistoryAlarm(const std::string &eventId) { return m_historyPtr->DelAlarm(eventId); }
}  // namespace xboard
}  // namespace xbrother