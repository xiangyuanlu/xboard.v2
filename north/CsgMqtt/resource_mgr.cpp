#include "resource_mgr.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <unistd.h>

#include "file_mgr.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

ResourceMgr::ResourceMgr() {
  resourceFilePath = "/xbrother/app/xtemplate/norths/CsgMqttNorth/config.xlsx";
  temFilePath = "/xbrother/app/xtemplate/norths/CsgMqttNorth/temConfig.xlsx";
  au02id = "";
  isReg = false;
}

bool ResourceMgr::Init(std::shared_ptr<CsgMqttOption> option) {
  if (option == nullptr) {
    Error("csgshou mqtt resourceMgr init faild,option is NULL");
    return false;
  } else {
    au02id = option->au02id;
    pushInterval = option->iPushInterval;
  }

  //清理旧数据
  ridThirdSpot.clear();
  devRidThirdSpot.clear();
  ridThirdDevice.clear();
  timestampMap.clear();

  if (!resource::SHRCenter::GetInstance().UpdateResource()) {
    return false;
  }
  const nlohmann::json& resJson = resource::SHRCenter::GetInstance().GetResource();
  std::lock_guard<std::mutex> guard(resourceFileMutex);
  if (!FileMgr::Exist(resourceFilePath)) {
    FileMgr::SaveResource(resourceFilePath, resJson);
  } else {
    FileMgr::Rm(resourceFilePath);
    FileMgr::SaveResource(resourceFilePath, resJson);
  }
  FileMgr::UpdateResource(resourceFilePath, resJson);
  return ParseResource(resJson);
}

void ResourceMgr::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  std::lock_guard<std::mutex> lock(resourceMutex);
  //删除设备
  std::vector<std::string> resourceIDs;
  for (auto& deviceRID : resource_ids->resource_id()) {
    resourceIDs.push_back(deviceRID);
    std::vector<std::string> spotIDs;
    if (ridThirdDevice.find(deviceRID) != ridThirdDevice.end()) {
      ridThirdDevice.erase(deviceRID);
    }
    if (devRidThirdSpot.find(deviceRID) != devRidThirdSpot.end()) {
      //删除测点
      for (auto thirdSpot : devRidThirdSpot[deviceRID]) {
        if (ridThirdSpot.find(thirdSpot->resourceid) != ridThirdSpot.end()) {
          ridThirdSpot.erase(thirdSpot->resourceid);
        }
      }
      devRidThirdSpot.erase(deviceRID);
    }
  }
  PrintTopic();
}

void ResourceMgr::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {
  std::lock_guard<std::mutex> lock(resourceMutex);
  AddNewDevice(*resources);
}

void ResourceMgr::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {
  std::set<std::string> deviceTypes;

  for (auto& device_type : templateIDs->device_type()) {
    deviceTypes.emplace(device_type.data());
  }
  const nlohmann::json& resourceJson = resource::SHRCenter::GetInstance().GetResource();
  UpdateResouce(resourceJson, deviceTypes);
  //清除缓存
  ridThirdSpot.clear();
  ridThirdDevice.clear();
  devRidThirdSpot.clear();

  //重新解析
  ParseResource(resourceJson);
}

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

      for (size_t j = 0; j < devices.size(); j++) {
        //解析设备
        const nlohmann::json& device = devices[j];
        const nlohmann::json& deviceAttribute = device["attributes"];
        std::string deviceName = deviceAttribute["name"];
        std::string deviceID = device["device_id"];
        std::string devResourceID = device["resource_id"];
        auto deviceInfoIter = deviceInfo.find(deviceName);
        if (deviceInfoIter == deviceInfo.end() || deviceInfoIter->second.empty()) {
          continue;
        }

        std::shared_ptr<ThirdDevice> thirdDevice = std::make_shared<ThirdDevice>();
        thirdDevice->thirdDeviceType = deviceInfoIter->second[third_device_type];
        thirdDevice->deviceTypeName = deviceInfoIter->second[gj_device_name];
        thirdDevice->deviceid = deviceID;
        thirdDevice->deviceName = deviceName;

        //设备信息存入rid-设备信息map
        ridThirdDevice[devResourceID] = thirdDevice;

        //解析设备内测点
        for (int k = 0, arraySize = spotsArray.size(); k < arraySize; k++) {
          const nlohmann::json& spot = spotsArray[k];
          std::string spotID = spot["id"];
          std::string spotIDWithDeviceType = deviceType + "_" + spotID;
          auto spotsInfoIter = spotsInfo.find(spotIDWithDeviceType);
          if (spotsInfoIter == spotsInfo.end()) {
            continue;
          }

          //构建测点
          std::shared_ptr<ThirdSpotValue> thirdSpot = std::make_shared<ThirdSpotValue>();

          if (spotsInfoIter->second.size() > third_spot_name && spotsInfoIter->second[third_spot_name] != "") {
            thirdSpot->name = spotsInfoIter->second[third_spot_name];
          } else {
            thirdSpot->name = spotsInfoIter->second[gj_spot_name];
          }
          if (spotsInfoIter->second[third_spot_id] == "") {
            continue;
          }
          thirdSpot->spotid = spotsInfoIter->second[third_spot_id];

          std::string spotRid = devResourceID + "_" + spotID;
          thirdSpot->resourceid = spotRid;
          //构建告警规则
          ridThirdSpot[spotRid] = thirdSpot;
          if (devRidThirdSpot.find(devResourceID) == devRidThirdSpot.end()) {
            std::vector<std::shared_ptr<ThirdSpotValue>> vec;
            vec.push_back(thirdSpot);
            devRidThirdSpot[devResourceID] = vec;
          } else {
            devRidThirdSpot[devResourceID].push_back(thirdSpot);
          }
        }
      }
      deviceTypes.emplace_back(deviceType);
    }
    PrintTopic();
    bool updateMapper = false;
    int oidCount = 0;
  } catch (const std::exception& e) {
    Error("csgshou mqtt pareseResource error: {} ", e.what());
    return false;
  }

  return true;
}

void ResourceMgr::AddNewDevice(const nlohmann::json& resJson) {
  auto deviceInfo = FileMgr::GetDeviceInfo(resourceFilePath);
  auto spotsInfo = FileMgr::getSpotInfo(resourceFilePath, resJson);
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //以设备类型分组的一组设备、测点
      auto& resourceGroup = resJson[i];
      auto& deviceList = resourceGroup["devices"];
      auto& spotList = resourceGroup["spots"];
      std::string deviceType = resourceGroup["device_type"];

      for (int j = 0, count = deviceList.size(); j < count; j++) {
        const nlohmann::json& device = deviceList[j];
        //设备RID
        std::string deviceResourceID = device["resource_id"];
        const nlohmann::json& deviceAttribute = device["attributes"];
        std::string deviceName = deviceAttribute["name"];
        //北向已经加载的设备跳过
        if (ridThirdDevice.find(deviceResourceID) != ridThirdDevice.end()) {
          continue;
        } else {
          //未加载的从配置表中获取映射

          auto deviceInfoIter = deviceInfo.find(deviceName);
          //是配置表中存在的设备则跳过
          if (deviceInfoIter != deviceInfo.end()) {
            continue;
          }
          //构建第三方设备
          std::string deviceID = device["device_id"];
          std::string devResourceID = device["resource_id"];

          std::shared_ptr<ThirdDevice> thirdDevice = std::make_shared<ThirdDevice>();
          thirdDevice->thirdDeviceType = deviceInfoIter->second[third_device_type];
          thirdDevice->deviceTypeName = deviceInfoIter->second[gj_device_name];
          thirdDevice->deviceid = deviceID;
          thirdDevice->deviceName = deviceName;

          //设备信息存入rid-设备信息map
          ridThirdDevice[devResourceID] = thirdDevice;
          //解析设备内测点
          for (int k = 0, arraySize = spotList.size(); k < arraySize; k++) {
            const nlohmann::json& spot = spotList[j];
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

            std::string spotRid = devResourceID + "_" + spotID;
            thirdSpot->resourceid = spotRid;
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
      }
    }
    PrintTopic();
  } catch (const std::exception& e) {
    Error("get resource_id from resource error:", e.what());
  }
}

void ResourceMgr::UpdateResouce(const nlohmann::json& resources, std::set<std::string>& deviceTypes) {
  FileMgr::UpdateResource(resourceFilePath, deviceTypes, resources);
}

void ResourceMgr::CreatResource() {
  const nlohmann::json& resourceJson = resource::SHRCenter::GetInstance().GetResource();
  std::lock_guard<std::mutex> guard(resourceFileMutex);
  FileMgr::SaveResource(resourceFilePath, resourceJson);
}

std::pair<std::string, std::string> ResourceMgr::ProcessSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                                                  const std::shared_ptr<std::vector<SpotValue>>& spotValues, std::vector<std::string>& alarmJsonStrs) {
  std::string resVal;
  std::lock_guard<std::mutex> guard(resourceMutex);
  auto deviceIter = ridThirdDevice.find(boardInfo->resource_id);
  if (deviceIter == ridThirdDevice.end()) {
    return std::make_pair(boardInfo->resource_id, "");
  }
  //实时数据相关
  nlohmann::json resultJson;
  nlohmann::json data;
  nlohmann::json deviceVal;
  resultJson["device"] = deviceIter->second->thirdDeviceType;
  resultJson["origin"] = 0;

  for (auto& spotValue : *spotValues) {
    auto ridThirdSpotIter = ridThirdSpot.find(spotValue.resource_id);
    if (ridThirdSpotIter == ridThirdSpot.end()) {
      continue;
    } else {
      auto timestampIter = timestampMap.find(spotValue.resource_id);
      if (timestampIter == timestampMap.end()) {
        timestampMap.emplace(spotValue.resource_id, 0);
      }
      //周期或变化推送
      if (spotValue.timestamp - timestampMap[spotValue.resource_id] >= pushInterval ||
          spotValue.value != ridThirdSpotIter->second->value) {
        nlohmann::json spotval;
        spotval["origin"] = spotValue.timestamp;
        spotval["value"] = spotValue.value;
        timestampMap[spotValue.resource_id] = spotValue.timestamp;
        ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
        ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
        data[ridThirdSpot[spotValue.resource_id]->spotid] = spotval;
      }
      ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
      ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
    }
  }
  //没有需要更新的点本次不推送
  if (data.empty()) {
    return std::make_pair("", "");
  }
  resultJson["datas"] = data;
  resVal = resultJson.dump();
  return std::make_pair(boardInfo->resource_id, resVal);
}

std::pair<std::string, std::string> ResourceMgr::UpdateSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                                                 const std::shared_ptr<std::vector<SpotValue>>& spotValues, std::vector<std::string>& alarmJsonStrs) {
  std::string resVal;
  std::lock_guard<std::mutex> guard(resourceMutex);
  auto deviceIter = ridThirdDevice.find(boardInfo->resource_id);
  if (deviceIter == ridThirdDevice.end()) {
    Debug("cache board {} not in cache", boardInfo->resource_id);
    return std::make_pair(boardInfo->resource_id, "");
  }
  Debug("cache board {} in cache", boardInfo->resource_id);
  //更新快照
  for (auto& spotValue : *spotValues) {
    auto ridThirdSpotIter = ridThirdSpot.find(spotValue.resource_id);
    if (ridThirdSpotIter == ridThirdSpot.end()) {
      Debug("cache spot {} not in cache", spotValue.resource_id);
      continue;
    } else {
      auto timestampIter = timestampMap.find(spotValue.resource_id);
      if (timestampIter == timestampMap.end()) {
        timestampMap.emplace(spotValue.resource_id, 0);
      }

      //如果设备状态为中断则推送0值,时间取最后一次时间
      if (boardInfo->status == XbrotherStatus::CommunicationError || boardInfo->status == XbrotherStatus::StopCollect) {
        spotValue.value = "0";
        ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
        spotValue.timestamp = ridThirdSpot[spotValue.resource_id]->timestamp;
      } else {
        //实时更新
        Debug("cache spot {} value {}", spotValue.resource_id, spotValue.value);
        ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
        ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
      }
    }
    //检查该设备是否到推送间隔
    auto timestampIter = timestampMap.find(boardInfo->resource_id);
    if (timestampIter == timestampMap.end()) {
      timestampMap.emplace(boardInfo->resource_id, 0);
    }
  }
  //没到推送间隔不推送
  return std::make_pair(boardInfo->resource_id, "");
}

std::pair<std::string, std::string> ResourceMgr::GetDeviceData(const std::string& boardID) {
  std::string resVal;
  std::lock_guard<std::mutex> guard(resourceMutex);
  auto deviceIter = ridThirdDevice.find(boardID);
  if (deviceIter == ridThirdDevice.end()) {
    return std::make_pair(boardID, "");
  }

  //设备超过间隔就推送
  // if (boardInfo->timestamp - timestampMap[boardInfo->resource_id] >= pushInterval) {
  //更新推送时间
  // timestampMap[boardID] = boardInfo->timestamp;
  //设备信息相关
  nlohmann::json resultJson;
  nlohmann::json data = nlohmann::json::array();
  nlohmann::json deviceVal;
  resultJson["device"] = deviceIter->second->thirdDeviceType;
  resultJson["origin"] = 0;

  auto iter = devRidThirdSpot.find(boardID);
  if (iter == devRidThirdSpot.end()) {
    return std::make_pair(boardID, "");
  }

  //打包测点数据
  for (auto spotPtr : iter->second) {
    if (spotPtr->timestamp <= 0) {
      continue;
    }
    nlohmann::json spotval;
    spotval["origin"] = spotPtr->timestamp;
    spotval["value"] = spotPtr->value;
    data[ridThirdSpot[spotPtr->resourceid]->spotid] = spotval;
    resultJson["origin"] = spotPtr->timestamp;
  }
  //防止刚启动无测点值更新时造成推送报文无测点信息
  if (data.empty()) {
    return std::make_pair(boardID, resVal);
  }
  resultJson["datas"] = data;
  resVal = resultJson.dump();
  return std::make_pair(boardID, resVal);
}

std::vector<std::string> ResourceMgr::GetBoards() {
  std::vector<std::string> res;
  std::lock_guard<std::mutex> guard(resourceMutex);
  for (auto& pair : devRidThirdSpot) {
    res.push_back(pair.first);
  }
  return res;
}

std::string ResourceMgr::GetFilePath() {
  std::lock_guard<std::mutex> guard(resourceFileMutex);
  return resourceFilePath;
}

std::string ResourceMgr::GetTemFilePath() {
  return temFilePath;
}

void ResourceMgr::MoveTemFilePath() {
  std::lock_guard<std::mutex> guard(resourceFileMutex);
  std::string command = "mv " + temFilePath + " " + resourceFilePath;
  system(command.c_str());
}

bool ResourceMgr::CheckTemFile() {
  // TODO 校验临时配置表
  return true;
}

void ResourceMgr::CleanTemFile() {
  unlink(temFilePath.c_str());
}

std::string ResourceMgr::GetDeviceDataTopicByRid(const std::string& resourceID) {
  std::string res = "";
  std::lock_guard<std::mutex> guard(resourceMutex);
  auto ThirdDeviceIter = ridThirdDevice.find(resourceID);
  if (ThirdDeviceIter == ridThirdDevice.end()) {
    return "";
  } else {
    res = "/guian/" + au02id + "/" +
          ThirdDeviceIter->second->deviceid + "/property/post";
    return res;
  }
}

void ResourceMgr::PrintTopic() {
  for (auto& iter : ridThirdDevice) {
    std::string deviceTopic = GetDeviceDataTopicByRid(iter.first);
    Info("board: {} topic: {}", iter.first, deviceTopic);
  }
}

int ResourceMgr::GetPushInterval() {
  return pushInterval;
}

}  // namespace xboard
}  // namespace xbrother
