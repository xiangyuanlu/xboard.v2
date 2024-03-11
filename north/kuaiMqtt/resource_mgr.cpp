#include "resource_mgr.h"

namespace xbrother {
namespace xboard {

ResourceMgr::ResourceMgr() {
}

void ResourceMgr::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
}

void ResourceMgr::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {
  std::lock_guard<std::mutex> lock(resourceMutex);
  auto ridVector = GetRIDFromResource(*resources);
}

void ResourceMgr::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {}

bool ResourceMgr::ParseResource(const nlohmann::json& resJson) {
  std::lock_guard<std::mutex> lock(resourceMutex);
  auto deviceInfo = FileMgr::GetDeviceInfo(resourceFilePath);
  auto spotsInfo = FileMgr::getSpotInfo(resourceFilePath, resJson);
  std::vector<std::string> deviceTypes;
  try {
    for (size_t i = 0; i < resJson.size(); i++) {
      const nlohmann::json& resourceGroup = resJson[i];
      const std::string deviceType = resourceGroup["device_type"];
      const nlohmann::json& devices = resourceGroup["devices"];
      const nlohmann::json& spotsArray = resourceGroup["spots"];

      auto deviceInfoIter = deviceInfo.find(deviceType);
      if (deviceInfoIter == deviceInfo.end()) {
        continue;
      }
      for (size_t j = 0; j < devices.size(); j++) {
        //解析设备
        const nlohmann::json& device = devices[j];
        std::string deviceName = device["name"];
        std::string deviceID = device["device_id"];
        std::string devResourceID = device["resource_id"];

        std::shared_ptr<ThirdDevice> thirdDevice = std::make_shared<ThirdDevice>();
        thirdDevice->thirdDeviceType = deviceInfoIter->second[third_device_type];
        thirdDevice->deviceTypeName = deviceInfoIter->second[third_device_name];
        thirdDevice->deviceid = deviceID;
        thirdDevice->deviceName = deviceName;

        //设备信息存入rid-设备信息map
        ridThirdDevice[devResourceID] = thirdDevice;

        //解析设备内测点
        for (int k = 0, arraySize = spotsArray.size(); k < arraySize; k++) {
          const nlohmann::json& spot = spotsArray[j];
          std::string spotID = spot["id"];
          std::string spotIDWithDeviceType = deviceType + "_" + spotID;
          auto spotsInfoIter = spotsInfo.find(spotIDWithDeviceType);
          if (spotsInfoIter == spotsInfo.end()) {
            continue;
          }

          //构建测点
          std::shared_ptr<ThirdSpotValue> thirdSpot = std::make_shared<ThirdSpotValue>();
          if (spotsInfoIter->second[third_spot_name] != "") {
            thirdSpot->name = spotsInfoIter->second[third_spot_name];
          } else {
            thirdSpot->name = spotsInfoIter->second[gj_spot_name];
          }
          thirdSpot->spotid = spotsInfoIter->second[third_spot_id];
          thirdSpot->unit = spotsInfoIter->second[spot_unit];

          std::string spotRid = devResourceID + "_" + spotID;
          ridThirdSpot[spotRid] = thirdSpot;
          if (devRidThirdSpot.find(devResourceID) == devRidThirdSpot.end()) {
            std::vector<std::shared_ptr<ThirdSpotValue>> vec;
            vec.push_back(thirdSpot);
            devRidThirdSpot[devResourceID] = vec;
          } else {
            devRidThirdSpot[devResourceID].push_back(thirdSpot);
          }
          //构建告警点
        }
      }
      deviceTypes.emplace_back(deviceType);
    }
    bool updateMapper = false;
    int oidCount = 0;

  } catch (const std::exception& e) {
    return false;
  }

  return true;
}

std::vector<std::string> ResourceMgr::GetRIDFromResource(const nlohmann::json& resJson) {
  std::vector<std::string> res;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //以设备类型分组的一组设备、测点
      auto& resourceGroup = resJson[i];
      auto& deviceList = resourceGroup["devices"];
      auto& spotList = resourceGroup["spots"];
      for (int j = 0, count = deviceList.size(); j < count; j++) {
        //设备RID
        std::string deviceResource_id = deviceList[j]["resource_id"];
        res.emplace_back(deviceResource_id);
        //解析该设备的一组测点
        for (int si = 0, sn = spotList.size(); si < sn; si++) {
          //测点
          std::string sid = spotList[si]["id"];
          std::string spotResource_id = deviceResource_id + '_' + sid;
          res.emplace_back(spotResource_id);
        }
      }
    }
  } catch (const std::exception& e) {
    Error("get resource_id from resource error:", e.what());
  }
  return res;
}

}  // namespace xboard
}  // namespace xbrother