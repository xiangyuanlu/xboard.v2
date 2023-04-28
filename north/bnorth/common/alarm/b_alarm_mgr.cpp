#include "b_alarm_mgr.h"

#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"
#include "src/b_center.h"
namespace xbrother {
namespace xboard {
BAlarmMgr::BAlarmMgr() {
  m_activePtr = std::make_shared<BAlarmActive>();
  m_historyPtr = std::make_shared<BAlarmHistory>();
}
BAlarmMgr::~BAlarmMgr() {}

int BAlarmMgr::AddRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  BCenter::GetInstance().LssuedAlarmRule(reId, rule, type, "Add");
  return SUCCESS_X;
}

int BAlarmMgr::GetRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  BCenter::GetInstance().LssuedAlarmRule(reId, rule, type, "Get");
  return SUCCESS_X;
}

int BAlarmMgr::UpdateRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  BCenter::GetInstance().LssuedAlarmRule(reId, rule, type, "Update");
  return SUCCESS_X;
}

int BAlarmMgr::DelRule(const string &reId, const string &type) {
  // to do 需要做id转换
  std::string rule;
  BCenter::GetInstance().LssuedAlarmRule(reId, rule, type, "Delete");
  return SUCCESS_X;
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