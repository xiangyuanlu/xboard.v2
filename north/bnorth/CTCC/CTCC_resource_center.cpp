#include "CTCC_resource_data.h"
namespace xbrother {
namespace xboard {
bool ResourceDataMgr::GetResourceData(const std::string &id, ResourceData &data) {
  auto it = m_mapResource.find(id);
  if (it != m_mapResource.end()) {
    data = it->second;
    return true;
  }
  return false;
}

bool ResourceDataMgr::SetResourceData(const std::string &id, const ResourceData &data) {
  m_mapResource[id] = data;
  return true;
}

bool ResourceDataMgr::GetDecivceResource(const std::string &deviceId, std::vector<ResourceData> &resources) {
  for (auto &[key, value] : m_mapResource) {
    if (value.deviceID == deviceId) {
      resources.push_back(value);
    }
  }
  return true;
}

bool ResourceDataMgr::GetDevices(std::set<std::string> &devices) {
  devices = m_devices;
  return true;
}

std::string ResourceDataMgr::GetAllAlarmRuleStr() {
  nlohmann::json jsRuleMap;
  for (auto &[key, resourceData] : m_mapResource) {
    if (EnumType(atoi(resourceData.SPType.c_str())) != EnumType::TI) continue;
    if (resourceData.alarmLevel.empty() || resourceData.alarmLevel == "0" || resourceData.alarmThreshold.empty() ||
        resourceData.operators.empty() || resourceData.optionID.empty() || resourceData.startDelay.empty() ||
        resourceData.endDelay.empty()) {
      Error("bnorth: deviceid:{}, spid:{} alarm rule data incomplete", resourceData.deviceID, resourceData.SPID);
      continue;
    }
    AlarmDataConvert::CTCCRule2Json(resourceData, jsRuleMap);
  }
  return jsRuleMap.dump();
}

std::string ResourceDataMgr::GetAllStorageRuleStr() {
  // std::vector<std::pair<std::string, std::string>> rules;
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
    StorageDataConvert::
    // StorageDataConvert::Resource2JRules(resourceData,rules);
    // StorageRule storageRule;
    // std::string strRule;
    // StorageDataConvert::ResourceData2StorageRule(resourceData, storageRule);
    // StorageDataConvert::Storage2Json(storageRule, strRule);
    // m_storageMgr->AddStorageRule(resourceData.resourceID, strRule);
  }
}
}  // namespace xboard
}  // namespace xbrother