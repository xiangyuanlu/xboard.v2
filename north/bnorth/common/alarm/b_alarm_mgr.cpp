#include "b_alarm_mgr.h"

#include <nlohmann/json.hpp>

#include "b_alarm_index.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {
BAlarmMgr::BAlarmMgr() {
  m_activePtr = std::make_shared<BAlarmActive>();
  m_historyPtr = std::make_shared<BAlarmHistory>();
}
BAlarmMgr::~BAlarmMgr() {}

int BAlarmMgr::Init() {
  ResourceMgr::GetInstance()->RegisterParseNotic("AlarmResource",
                                                 std::bind(&BAlarmMgr::ParseRule, this, std::placeholders::_1));
  return SUCCESS_X;
}

int BAlarmMgr::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) {
  if (deviceSpots.thirdDid.empty() || deviceSpots.spotProxys.empty()) {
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
  if (itDeviceId == resourceIndexs.end() || itSpid == resourceIndexs.end() || itReid == resourceIndexs.end() ||
      itSPName == resourceIndexs.end() || itNiceName == resourceIndexs.end() || itOperator == resourceIndexs.end() ||
      itOptionId == resourceIndexs.end() || itLevel == resourceIndexs.end() || itThreshold == resourceIndexs.end() ||
      itStartDelay == resourceIndexs.end() || itEndDelay == resourceIndexs.end() || itPeriod == resourceIndexs.end() ||
      itAbsoluteVal == resourceIndexs.end() || itRelativeVal == resourceIndexs.end() ||
      itHysteresisl == resourceIndexs.end()) {
    return SUCCESS_X;
  }

  auto rowDataIt = deviceSpots.spotProxys.begin();
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    TelcomRule ruleObj;
    RecoureData resourceData;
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
    if (atoi(resourceData.alarmLevel.c_str()) <= 0) {
      continue;
    }
    ruleObj.alarmLevel = atoi(resourceData.alarmLevel.c_str());
    ruleObj.alarmOperator = resourceData.operators;
    ruleObj.ruleId = resourceData.deviceID + "-" + resourceData.resourceID;
    ruleObj.name = resourceData.SPName;
    ruleObj.niceName = resourceData.SpNiceName;
    ruleObj.startDelay = atoi(resourceData.startDelay.c_str());
    ruleObj.endDelay = atoi(resourceData.endDelay.c_str());
    ruleObj.threshold = atof(resourceData.alarmThreshold.c_str());
    ruleObj.hysteresis = atof(resourceData.hysteresis.c_str());
    std::string jsonRule;
    AlarmDataConvert::Rule2Json(ruleObj, jsonRule);
    AddRule(resourceData.resourceID, jsonRule, RULETYPE_ALARM);
    m_mapResoure[ruleObj.ruleId] = resourceData;

    rowDataIt++;
  }

  /*std::unordered_map<int, int> m_device2sourceIndex;  //设备访问索引对应表格中的索引
  std::unordered_map<int, int> m_spot2sourceIndex;    //测点访问索引对应表格中的索引
  DeviceProxy<SpotResource, DeviceResource> deviceSpotsResource;  //设备和测点信息资源
  deviceSpotsResource.thirdDid = deviceSpots.thirdDid;

  auto rowDataIt = deviceSpots.spotProxys.begin();
  //任意选取一行，得到设备信息
  for (const auto &[key, value] : deviceIndexs) {
    auto indexIt = resourceIndexs.find(key);
    if (indexIt != resourceIndexs.end()) m_device2sourceIndex[value] = indexIt->second;
  }
  for (const auto &[key, value] : spotIndexs) {
    auto indexIt = resourceIndexs.find(key);
    if (indexIt != resourceIndexs.end()) m_spot2sourceIndex[value] = indexIt->second;
  }
  const auto &rowData = rowDataIt->second.spotData;

  deviceSpotsResource.deviceData.resize(m_device2sourceIndex.size());
  for (auto &[indexInDevice, indexInSource] : m_device2sourceIndex) {
    deviceSpotsResource.deviceData[indexInDevice] = rowData[indexInSource];
  }
  //加载需要缓存的测点信息
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    SpotProxy<SpotResource> spotResource;
    spotResource.spotData.spotMessage.resize(m_spot2sourceIndex.size());
    for (auto &[indexInSpot, indexInSource] : m_spot2sourceIndex) {
      spotResource.spotData.spotMessage[indexInSpot] = rowDataIt->second.spotData[indexInSource];
    }
    spotResource.spid = rowDataIt->second.spid;
    spotResource.resourceID = rowDataIt->second.resourceID;

    rowDataIt++;
  }*/

  //在此添加规则

  return SUCCESS_X;
}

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