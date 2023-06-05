#include "b_alarm_mgr.h"

#include <nlohmann/json.hpp>

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "resource/resource_mgr.h"
#include "src/b_center.h"

namespace xbrother {
namespace xboard {
BAlarmMgr::BAlarmMgr() {
  m_activePtr = std::make_shared<BAlarmActive>();
  m_historyPtr = std::make_shared<BAlarmHistory>();
}
BAlarmMgr::~BAlarmMgr() {}

int BAlarmMgr::Init() {
  // ResourceMgr::GetInstance()->RegisterParseNotic("AlarmResource",
  //                                                std::bind(&BAlarmMgr::ParseRule, this, std::placeholders::_1));
  return SUCCESS_X;
}

int BAlarmMgr::Clear() {
  m_mapResource.clear();
  m_devices.clear();
  m_activePtr->Clear();
  m_historyPtr->Clear();
  return SUCCESS_X;
}

int BAlarmMgr::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) {
  /*if (deviceSpots.thirdDid.empty() || deviceSpots.spotProxys.empty()) {
    return SUCCESS_X;
  }
  auto resourceIndexs = ResourceMgr::GetInstance()->GetResourceIndex().GetSourceIndexs();
  auto itDeviceId = resourceIndexs.find(AlarmAttributeLabel::THIRDD_ID);
  auto itSpid = resourceIndexs.find(AlarmAttributeLabel::SPID);
  auto itReid = resourceIndexs.find(AlarmAttributeLabel::RESOURCE_ID);
  auto itSPName = resourceIndexs.find(AlarmAttributeLabel::SPNAME);
  auto itNiceName = resourceIndexs.find(AlarmAttributeLabel::SPNICENAME);

  auto itOperator = resourceIndexs.find(AlarmAttributeLabel::OPERATOR);
  auto itOptionId = resourceIndexs.find(AlarmAttributeLabel::OPTION_ID);
  auto itLevel = resourceIndexs.find(AlarmAttributeLabel::ALARM_LEVEL);
  auto itThreshold = resourceIndexs.find(AlarmAttributeLabel::ALARM_THRESHOLD);
  auto itStartDelay = resourceIndexs.find(AlarmAttributeLabel::START_DELAY);
  auto itEndDelay = resourceIndexs.find(AlarmAttributeLabel::END_DELAY);
  auto itPeriod = resourceIndexs.find(AlarmAttributeLabel::PERIOD);
  auto itAbsoluteVal = resourceIndexs.find(AlarmAttributeLabel::ABSOLUTEVAL);
  auto itRelativeVal = resourceIndexs.find(AlarmAttributeLabel::RELATIVEVAL);
  auto itHysteresisl = resourceIndexs.find(AlarmAttributeLabel::HYSTERESIS);
  auto itSPType = resourceIndexs.find(AlarmAttributeLabel::SPType);
  if (itDeviceId == resourceIndexs.end() || itSpid == resourceIndexs.end() || itReid == resourceIndexs.end() ||
      itSPName == resourceIndexs.end() || itNiceName == resourceIndexs.end() || itOperator == resourceIndexs.end() ||
      itOptionId == resourceIndexs.end() || itLevel == resourceIndexs.end() || itThreshold == resourceIndexs.end() ||
      itStartDelay == resourceIndexs.end() || itEndDelay == resourceIndexs.end() || itPeriod == resourceIndexs.end() ||
      itAbsoluteVal == resourceIndexs.end() || itRelativeVal == resourceIndexs.end() ||
      itHysteresisl == resourceIndexs.end() || itSPType == resourceIndexs.end()) {
    return SUCCESS_X;
  }
  m_devices.insert(deviceSpots.thirdDid);

  auto rowDataIt = deviceSpots.spotProxys.begin();
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    TelcomRule ruleObj;
    ResourceData resourceData;
    auto ruleData = rowDataIt->second.spotData;

    resourceData.deviceID = ruleData[itDeviceId->second];
    resourceData.SPID = ruleData[itSpid->second];
    resourceData.resourceID = ruleData[itReid->second];
    resourceData.SPName = ruleData[itSPName->second];
    resourceData.SpNiceName = ruleData[itNiceName->second];
    resourceData.operators = ruleData[itOperator->second];
    resourceData.optionID = ruleData[itOptionId->second];
    resourceData.alarmLevel = ruleData[itLevel->second];
    resourceData.alarmThreshold = ruleData[itThreshold->second];
    resourceData.startDelay = ruleData[itStartDelay->second];
    resourceData.endDelay = ruleData[itEndDelay->second];
    resourceData.period = ruleData[itPeriod->second];
    resourceData.absoluteVal = ruleData[itAbsoluteVal->second];
    resourceData.relativeVal = ruleData[itRelativeVal->second];
    resourceData.hysteresis = ruleData[itHysteresisl->second];
    resourceData.SPType = ruleData[itSPType->second];

    auto id = resourceData.deviceID + "-" + resourceData.SPID;
    m_mapResource[id] = resourceData;
    rowDataIt++;
    if (atoi(resourceData.alarmLevel.c_str()) <= 0) {
      continue;
    }
    AlarmDataConvert::Resource2CTCRule(resourceData, ruleObj);
    std::string jsonRule;
    AlarmDataConvert::CTCRule2Json(ruleObj, jsonRule);
    AddRule(resourceData.resourceID, jsonRule, RULETYPE_ALARM);
  }*/

  return SUCCESS_X;
}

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
  AlarmDataConvert::Resource2CTCRule(data, ruleObj);
  std::string jsonRule;
  AlarmDataConvert::CTCRule2Json(ruleObj, jsonRule);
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

int BAlarmMgr::AddRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, RULE_OP_ADD);
}

int BAlarmMgr::GetRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, RULE_OP_GET);
}

int BAlarmMgr::UpdateRule(const string &reId, string &rule, const string &type) {
  // to do 需要做id转换
  return m_lssuedAlarmRulefunc(reId, rule, type, RULE_OP_SET);
}

int BAlarmMgr::DelRule(const string &reId, const string &type) {
  // to do 需要做id转换
  std::string rule;
  return m_lssuedAlarmRulefunc(reId, rule, type, RULE_OP_DEL);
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