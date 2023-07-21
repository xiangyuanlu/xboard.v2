#include "HNEP_rule_center.h"

#include "HNEP_enum.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {
bool HNEPRuleDataMgr::ResetResource() {
  m_mapResource.clear();
  m_devices.clear();
  return true;
}
bool HNEPRuleDataMgr::GetRuleData(const std::string &id, HNEPResourceData &data) {
  auto it = m_mapResource.find(id);
  if (it != m_mapResource.end()) {
    data = it->second;
    return true;
  }
  return false;
}

bool HNEPRuleDataMgr::SetRuleData(const std::string &id, const HNEPResourceData &data) {
  m_mapResource[id] = data;
  return true;
}

bool HNEPRuleDataMgr::GetDecivceRules(const std::string &deviceId, std::vector<HNEPResourceData> &resources) {
  for (auto &[key, value] : m_mapResource) {
    if (value.deviceID == deviceId) {
      resources.push_back(value);
    }
  }
  return true;
}

bool HNEPRuleDataMgr::GetDevices(std::set<std::string> &devices) {
  devices = m_devices;
  return true;
}

std::string HNEPRuleDataMgr::GetAllAlarmRuleStr() {
  nlohmann::json jsRuleMap;
  for (auto &[key, resourceData] : m_mapResource) {
    if (resourceData.alarmLevel.empty() || resourceData.alarmLevel == "0" || resourceData.alarmThreshold.empty() ||
        resourceData.operators.empty() || resourceData.optionID.empty() || resourceData.startDelay.empty() ||
        resourceData.endDelay.empty()) {
      Error("bnorth: deviceid:{}, spid:{} alarm rule data incomplete", resourceData.deviceID, resourceData.SPID);
      continue;
    }
    // AlarmDataConvert::Resource2CTCCRuleJson(resourceData, jsRuleMap);
  }
  return jsRuleMap.dump();
}

std::string CTCCRulHNEPRuleDataMgreDataMgr::GetAllStorageRuleStr() {
  nlohmann::json jsRuleMap;
  for (auto &[key, resourceData] : m_mapResource) {
    if (EnumType(atoi(resourceData.SPType.c_str())) == EnumType::AI ||
        EnumType(atoi(resourceData.SPType.c_str())) == EnumType::DI) {
      continue;
    }
    if (resourceData.absoluteVal.empty() && resourceData.relativeVal.empty() && resourceData.period.empty()) {
      Error("bnorth: deviceid:{}, spid:{} storage rule data incomplete", resourceData.deviceID, resourceData.SPID);
      continue;
    }
    // StorageDataConvert::Resource2StorageJson(resourceData, jsRuleMap);
  }
  return jsRuleMap.dump();
}
}  // namespace xboard
}  // namespace xbrother