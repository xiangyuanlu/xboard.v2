#pragma once
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <unordered_map>

#include "src/b_define.h"

namespace xbrother {
namespace xboard {

class ResourceDataMgr {
 public:
  ResourceDataMgr() = default;
  ~ResourceDataMgr() = default;

  bool GetResourceData(const std::string &id, ResourceData &data);  //获取一个测点的资源信息

  bool SetResourceData(const std::string &id, const ResourceData &data);

  bool GetDecivceResource(const std::string &deviceId, std::vector<ResourceData> &resources);  //获取一个设备的资源信息

  bool GetDevices(std::set<std::string> &devices);

  bool AddResourceData(const std::string &id, const ResourceData &data) { m_mapResource[id] = data; }

  bool AddDevices(const std::string &device) { m_devices.insert(device); }

  std::string GetAllAlarmRuleStr();

  std::string GetAllStorageRuleStr();

 private:
  std::unordered_map<std::string, ResourceData> m_mapResource;
  std::set<std::string> m_devices;
};

}  // namespace xboard
}  // namespace xbrother