// #include "HNEP_rule_center.h"

// #include "HNEP_enum.h"
// #include "pkg/util/log/log.h"
// namespace xbrother {
// namespace xboard {
// bool HNEPRuleDataMgr::ResetResource() {
//   m_mapResource.clear();
//   m_devices.clear();
//   return true;
// }
// bool HNEPRuleDataMgr::GetRuleData(const std::string &id, HNEPResourceData &data) {
//   auto it = m_mapResource.find(id);
//   if (it != m_mapResource.end()) {
//     data = it->second;
//     return true;
//   }
//   return false;
// }

// bool HNEPRuleDataMgr::SetRuleData(const std::string &id, const HNEPResourceData &data) {
//   m_mapResource[id] = data;
//   return true;
// }

// bool HNEPRuleDataMgr::GetDecivceRules(const std::string &deviceId, std::vector<HNEPResourceData> &resources) {
//   for (auto &[key, value] : m_mapResource) {
//     if (value.DeviceID == deviceId) {
//       resources.push_back(value);
//     }
//   }
//   return true;
// }

// bool HNEPRuleDataMgr::GetDevices(std::set<std::string> &devices) {
//   devices = m_devices;
//   return true;
// }

// std::string HNEPRuleDataMgr::GetAllAlarmRuleStr() {
//   nlohmann::json jsRuleMap;
//   for (auto &[key, resourceData] : m_mapResource) {
//     if (resourceData.AlarmLevel.empty() || resourceData.AlarmLevel == "0" || resourceData.AlarmThreshold.empty() ||
//         resourceData.Operator.empty() || resourceData.OptionID.empty() || resourceData.StartDelay.empty() ||
//         resourceData.EndDelay.empty()) {
//       Error("bnorth: deviceid:{}, spid:{} alarm rule data incomplete", resourceData.deviceID, resourceData.SPID);
//       continue;
//     }
//   }

//   return jsRuleMap.dump();
// }

// std::string HNEPRuleDataMgr::GetAllStorageRuleStr() {
//   nlohmann::json jsRuleMap;
//   for (auto &[key, resourceData] : m_mapResource) {
//     if (EnumType(atoi(resourceData.SignalType.c_str())) == EnumType::AI ||
//         EnumType(atoi(resourceData.SignalType.c_str())) == EnumType::DI) {
//       continue;
//     }
//     if (resourceData.AbsoluteVal.empty() && resourceData.RelativeVal.empty() && resourceData.Period.empty()) {
//       Error("bnorth: deviceid:{}, spid:{} storage rule data incomplete", resourceData.deviceID, resourceData.SPID);
//       continue;
//     }
//   }
//   return jsRuleMap.dump();
// }
// }  // namespace xboard
// }  // namespace xbrother