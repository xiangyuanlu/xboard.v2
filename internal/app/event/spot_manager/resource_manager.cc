
#include "resource_manager.h"

#include <unistd.h>

#include <nlohmann/json.hpp>

#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {
// using internal::pkg::proto::common::ResourceIDs;

ResourceManager::ResourceManager() {}
ResourceManager::~ResourceManager() {}

// TODO:将初始化R-O-V分离
bool ResourceManager::Init() {
  resource::SHRCenter::GetInstance().Attach(shared_from_this());
  if (ProactiveUpdate()) {
    return ParseResource(resource::SHRCenter::GetInstance().GetResource());
  }
  return false;
}

bool ResourceManager::ProactiveUpdate() { return resource::SHRCenter::GetInstance().UpdateResource(); }

bool ResourceManager::ParseResource(const nlohmann::json& recourceJs) {
  //考虑内存不足的问题,直接解析r-o-v
  try {
    for (std::size_t i = 0, groupSize = recourceJs.size(); i < groupSize; i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      const nlohmann::json& resourceGroup = recourceJs[i];
      const nlohmann::json& devicesArray = resourceGroup["devices"];
      const nlohmann::json& spotsArray = resourceGroup["spots"];
      std::string deviceType = resourceGroup["device_type"];

      for (std::size_t j = 0, count = devicesArray.size(); j < count; j++) {
        //解析设备
        EventResourceInfo deviceRecource;
        const nlohmann::json& deviceBaseInfo = devicesArray[j];
        auto& DeviceAttr = deviceBaseInfo["attributes"];
        deviceRecource.deviceID = deviceBaseInfo["device_id"];
        deviceRecource.deviceName = DeviceAttr["name"];
        deviceRecource.deviceType = DeviceAttr["device_type"];
        deviceRecource.isDevice = true;
        deviceRecource.parentID = deviceBaseInfo["parent_id"];
        deviceRecource.resourceID = deviceBaseInfo["resource_id"];
        deviceRecource.seriesID = "";
        deviceRecource.spotID = "";
        deviceRecource.spotName = "";
        deviceRecource.transferParams = DeviceAttr["transfer"];
        deviceRecource.unit = "";
        deviceRecource.valueEnum = "";
        deviceRecource.valueType = DeviceAttr["device_type"];
        deviceRecource.deviceIndex = 0;
        std::string strSrc = deviceRecource.transferParams;
        std::string strPort;
        if (strSrc.find("ip") != strSrc.npos) {
          std::string strTemp = strSrc.substr(strSrc.find("ip=") + sizeof("ip=") - 1);
          std::string strTransfer = strTemp.substr(0, strTemp.find(";"));
          deviceRecource.deviceParent = strTransfer;

        } else if (strSrc.find("com") != strSrc.npos) {
          std::string strTemp = strSrc.substr(strSrc.find("com=") + sizeof("com=") - 1);
          std::string strTransfer = strTemp.substr(0, strTemp.find(";"));
          std::string strComDes = "COM";
          if (!strTransfer.empty()) {
            auto strNum = strTransfer.back();
            strComDes.push_back(strNum);
          }
          deviceRecource.deviceParent = strComDes;
        }
        if (strSrc.find("port") != strSrc.npos) {
          std::string strTemp = strSrc.substr(strSrc.find("port=") + sizeof("port=") - 1);
          strPort = strTemp.substr(0, strTemp.find(";"));
        }
        std::string strIPAndPort = deviceRecource.deviceParent + (strPort.empty() ? "" : std::string("_") + strPort);
        deviceRecource.local = strIPAndPort + "/" + deviceRecource.resourceID + ":" + deviceRecource.deviceName;
        m_mapSpotToDeviceInfo[deviceRecource.resourceID] = deviceRecource;

        //解析该设备的一组测点
        std::vector<std::string> spots;
        // std::string strDeviceInfoLog;
        // strDeviceInfoLog += "deviceID=" + deviceRecource.resourceID;
        // strDeviceInfoLog += ";deviceName=" + deviceRecource.deviceName;
        // strDeviceInfoLog += ";spots=";
        for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
          EventResourceInfo spotResource;
          const nlohmann::json& spotInfo = spotsArray[si];
          std::string sid = spotInfo["id"];

          spotResource.deviceID = deviceRecource.deviceID;
          spotResource.deviceName = deviceRecource.deviceName;
          spotResource.deviceParent = deviceRecource.deviceParent;
          spotResource.isDevice = false;
          spotResource.deviceType = deviceRecource.deviceType;
          spotResource.local = deviceRecource.local;
          spotResource.parentID = deviceRecource.parentID;
          spotResource.resourceID = deviceRecource.resourceID + "_" + sid;
          spotResource.seriesID = sid;
          spotResource.spotID = deviceRecource.resourceID + "_" + sid;
          spotResource.spotName = spotInfo["name"];
          spotResource.transferParams = DeviceAttr["transfer"];
          spotResource.unit = spotInfo["unit"];
          spotResource.valueEnum = "";
          spotResource.valueType = spotInfo["value_type"];
          m_mapSpotToDeviceInfo[spotResource.resourceID] = spotResource;
          spots.push_back(spotResource.resourceID);
          // strDeviceInfoLog += spotResource.resourceID + ",";
        }
        if (!deviceRecource.resourceID.empty() && !spots.empty()) {
          m_mapDeviceToSpot[deviceRecource.resourceID] = spots;
        }
        // Info("add a device to map.device info =({})", strDeviceInfoLog);
      }
    }
  } catch (const std::exception& e) {
    Error("Event update resource failed:{}", e.what());
    return false;
  }
  Info("Event update resource success");
  return true;
}

std::string ResourceManager::GetVualeType(const std::string& name) {
  auto it = m_mapSpotToDeviceInfo.find(name);
  if (it != m_mapSpotToDeviceInfo.end()) {
    return it->second.valueType;
  }
  return "";
}

bool ResourceManager::GetResourceInfo(const std::string& resourceID, EventResourceInfo& spot) {
  auto it = m_mapSpotToDeviceInfo.find(resourceID);
  if (it != m_mapSpotToDeviceInfo.end()) {
    spot = it->second;
    return true;
  }
  return false;
}

bool ResourceManager::GetSpotByDevice(const std::string& deviceID, std::vector<std::string>& spots) {
  auto it = m_mapDeviceToSpot.find(deviceID);
  if (it != m_mapDeviceToSpot.end()) {
    spots = it->second;
    return true;
  }
  return false;
}
void ResourceManager::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    std::string deviceID = resource_ids->resource_id(i);
    auto itSpot = m_mapSpotToDeviceInfo.find(resource_ids->resource_id(i));
    if (itSpot != m_mapSpotToDeviceInfo.end()) {
      m_mapSpotToDeviceInfo.erase(itSpot);
    }

    auto itDevice = m_mapDeviceToSpot.find(deviceID);
    if (itDevice != m_mapDeviceToSpot.end()) {
      for (auto& spID : itDevice->second) {
        auto itSubSpot = m_mapSpotToDeviceInfo.find(spID);
        if (itSubSpot != m_mapSpotToDeviceInfo.end()) {
          m_mapSpotToDeviceInfo.erase(itSubSpot);
        }
      }
      m_mapDeviceToSpot.erase(itDevice);
    }
  }
  Info("DevicesDeleted success");
}
void ResourceManager::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {
  ParseResource(*resources);
  Info("DevicesUpdate success");
}
void ResourceManager::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {}

}  // namespace xboard
}  // namespace xbrother