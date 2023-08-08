#pragma once
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <unordered_map>

#include "src/b_define.h"

namespace xbrother {
namespace xboard {

class CTCCRuleDataMgr {
 public:
  CTCCRuleDataMgr() = default;
  ~CTCCRuleDataMgr() = default;

  bool ResetResource();

  bool GetRuleData(const std::string &id, ResourceData &data);  //获取一个测点的资源信息

  bool SetRuleData(const std::string &id, const ResourceData &data);

  bool GetDecivceRules(const std::string &deviceId, std::vector<ResourceData> &resources);  //获取一个设备的资源信息

  bool GetDevices(std::set<std::string> &devices);

  void AddRuleData(const std::string &id, const ResourceData &data);

  void AddDevices(const std::string &device) { m_devices.insert(device); }

  std::string GetAllAlarmRuleStr();

  std::string GetAllStorageRuleStr();

  int GetAlarmRuleCount() { return m_alarmRuleCount; }
  int GetStorageRuleCount() { return m_storageRuleCount; }

 private:
  std::unordered_map<std::string, ResourceData> m_mapResource;
  std::set<std::string> m_devices;
  int m_alarmRuleCount{0};
  int m_storageRuleCount{0};
};

}  // namespace xboard
}  // namespace xbrother