#include "CTCC_rule_center.h"

#include "CTCC_center.h"
#include "CTCC_enum.h"
#include "alarm/b_alarm_data_convert.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/util/log/log.h"
#include "storage/b_storage_data_convert.h"
#include "storage/b_storage_mgr.h"
namespace xbrother {
namespace xboard {

void CTCCRuleDataMgr::AddRuleData(const std::string &id, const ResourceData &data) {
  m_mapResource[id] = data;
  if (EnumType(atoi(data.SPType.c_str())) == EnumType::TI) {
    m_alarmRuleCount++;
  }
  if (EnumType(atoi(data.SPType.c_str())) == EnumType::AI || EnumType(atoi(data.SPType.c_str())) == EnumType::DI) {
    m_storageRuleCount++;
  }
}

bool CTCCRuleDataMgr::ResetResource() {
  m_mapResource.clear();
  m_devices.clear();
  return true;
}
bool CTCCRuleDataMgr::GetRuleData(const std::string &id, ResourceData &data) {
  auto it = m_mapResource.find(id);
  if (it != m_mapResource.end()) {
    data = it->second;
    return true;
  }
  return false;
}

bool CTCCRuleDataMgr::SetRuleData(const std::string &id, const ResourceData &data) {
  m_mapResource[id] = data;

  bool retAlarm = false;
  bool retStorage = false;
  auto reID = data.resourceID;
  //更新告警规则
  BAlarmRule ruleObj;
  CTCCAlarmDataConvert::Resource2BAlarmRule(data, ruleObj);
  std::string strAlarmRule;
  AlarmDataConvert::BAlarmRule2Json(ruleObj, strAlarmRule);
  retAlarm = CTCCCenter::GetInstance().Context()->alarmMgr->SetAlarmRule(id, strAlarmRule);
  //更新存储规则
  BStorageRule storageRule;
  std::string strStorageRule;
  CTCCStorageDataConvert::ResourceData2StorageRule(data, storageRule);
  StorageDataConvert::BStorageRule2Json(storageRule, strStorageRule);
  retStorage = CTCCCenter::GetInstance().Context()->storageMgr->SetStorageRuleData(id, strStorageRule);
  return retAlarm && retStorage;
}

bool CTCCRuleDataMgr::GetDecivceRules(const std::string &deviceId, std::vector<ResourceData> &resources) {
  for (auto &[key, value] : m_mapResource) {
    if (value.deviceID == deviceId) {
      resources.push_back(value);
    }
  }
  return true;
}

bool CTCCRuleDataMgr::GetDevices(std::set<std::string> &devices) {
  devices = m_devices;
  return true;
}

std::string CTCCRuleDataMgr::GetAllAlarmRuleStr() {
  nlohmann::json jsRuleMap;
  for (auto &[key, resourceData] : m_mapResource) {
    if (EnumType(atoi(resourceData.SPType.c_str())) != EnumType::TI) continue;
    if (resourceData.alarmLevel.empty() || resourceData.alarmLevel == "0" || resourceData.alarmThreshold.empty() ||
        resourceData.operators.empty() || resourceData.optionID.empty() || resourceData.startDelay.empty() ||
        resourceData.endDelay.empty()) {
      Error("bnorth: deviceid:{}, spid:{} alarm rule data incomplete", resourceData.deviceID, resourceData.SPID);
      continue;
    }
    BAlarmRule objRule;
    CTCCAlarmDataConvert::Resource2BAlarmRule(resourceData, objRule);
    AlarmDataConvert::BitchBAlarmRule2Json(objRule, jsRuleMap);
  }
  return jsRuleMap.dump();
}

std::string CTCCRuleDataMgr::GetAllStorageRuleStr() {
  nlohmann::json jsRuleMap;
  for (auto &[key, resourceData] : m_mapResource) {
    if (EnumType(atoi(resourceData.SPType.c_str())) != EnumType::AI &&
        EnumType(atoi(resourceData.SPType.c_str())) != EnumType::DI) {
      continue;
    }
    if (resourceData.absoluteVal.empty() && resourceData.relativeVal.empty() && resourceData.period.empty()) {
      Error("bnorth: deviceid:{}, spid:{} storage rule data incomplete", resourceData.deviceID, resourceData.SPID);
      continue;
    }
    BStorageRule objRule;
    CTCCStorageDataConvert::ResourceData2StorageRule(resourceData, objRule);
    StorageDataConvert::BitchBStorage2Json(objRule, jsRuleMap);
  }
  return jsRuleMap.dump();
}
}  // namespace xboard
}  // namespace xbrother