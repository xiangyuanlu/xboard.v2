#include "resource_mgr.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <unistd.h>

#include "file_mgr.h"
#include "pkg/util/eeprom/eeprom.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

ResourceMgr::ResourceMgr() {
#if defined(__x86_64)
  resourceFilePath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/KuaiMqttNorth/config.xlsx";
  temFilePath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/KuaiMqttNorth/temConfig.xlsx";
#else
  resourceFilePath = "/xbrother/app/xtemplate/norths/KuaiMqttNorth/config.xlsx";
  temFilePath = "/xbrother/app/xtemplate/norths/KuaiMqttNorth/temConfig.xlsx";
#endif
  sncode = "";
  au02id = "";
  roomName = "";
  isReg = false;
}

bool ResourceMgr::Init(std::shared_ptr<KuaiMqttOption> option) {
  if (option == nullptr) {
    Error("kuaishou mqtt resourceMgr init faild,option is NULL");
    return false;
  } else {
    area = option->area;
    building = option->building;
    roomName = option->room;
    au02id = option->au02id;
    pushInterval = option->iPushInterval;
  }
  sncode = GetSNcode();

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

      auto deviceInfoIter = deviceInfo.find(deviceType);
      if (deviceInfoIter == deviceInfo.end() || deviceInfoIter->second.empty()) {
        continue;
      }
      for (size_t j = 0; j < devices.size(); j++) {
        //解析设备
        const nlohmann::json& device = devices[j];
        const nlohmann::json& deviceAttribute = device["attributes"];
        std::string deviceName = deviceAttribute["name"];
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
          if (spotsInfoIter->second.size() > spot_unit) {
            thirdSpot->unit = spotsInfoIter->second[spot_unit];
          }

          std::string spotRid = devResourceID + "_" + spotID;
          thirdSpot->resourceid = spotRid;
          //构建告警规则
          thirdSpot->rules = CreatAlarmRuleFromSpotInfo(spotsInfoIter->second);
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
    bool updateMapper = false;
    int oidCount = 0;
  } catch (const std::exception& e) {
    Error("kuaishou mqtt pareseResource error: {} ", e.what());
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
        //北向已经加载的设备跳过
        if (ridThirdDevice.find(deviceResourceID) != ridThirdDevice.end()) {
          continue;
        } else {
          //未加载的从配置表中获取映射

          auto deviceInfoIter = deviceInfo.find(deviceType);
          //是配置表中不存在的设备类型则跳过
          if (deviceInfoIter == deviceInfo.end()) {
            continue;
          }
          //构建第三方设备
          const nlohmann::json& deviceAttribute = device["attributes"];
          std::string deviceName = deviceAttribute["name"];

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
            thirdSpot->unit = spotsInfoIter->second[spot_unit];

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
  nlohmann::json data = nlohmann::json::array();
  nlohmann::json deviceVal;
  deviceVal["sn"] = sncode;
  deviceVal["dcu_id"] = au02id;
  deviceVal["device_name"] = deviceIter->second->deviceName;
  deviceVal["subcategory_name"] = deviceIter->second->deviceTypeName;
  deviceVal["device_type"] = deviceIter->second->thirdDeviceType;
  deviceVal["room"] = roomName;
  deviceVal["drawing_no"] = deviceIter->second->deviceName;
  deviceVal["parentid"] = deviceIter->second->parentid;
  nlohmann::json points = nlohmann::json::array();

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
        spotval["name"] = ridThirdSpotIter->second->name;
        spotval["pointid"] = ridThirdSpotIter->second->spotid;
        spotval["value"] = spotValue.value;
        spotval["unit"] = ridThirdSpotIter->second->unit;
        spotval["timestamp"] = std::to_string(spotValue.timestamp);
        points.push_back(spotval);
        std::string a = spotval["timestamp"];
        timestampMap[spotValue.resource_id] = spotValue.timestamp;

        ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
        ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
        auto events = CheckAlarm(ridThirdSpot[spotValue.resource_id]);
        int count = 1;
        for (auto& event : events) {
          nlohmann::json alarmJson;
          nlohmann::json alarmDatas = nlohmann::json::array();
          nlohmann::json alarmInfo;
          alarmInfo["sn"] = sncode;
          alarmInfo["dcu_id"] = au02id;
          alarmInfo["device_name"] = deviceIter->second->deviceName;
          alarmInfo["subcategory_name"] = deviceIter->second->deviceTypeName;
          alarmInfo["device_type"] = deviceIter->second->thirdDeviceType;
          alarmInfo["room"] = roomName;
          alarmInfo["drawing_no"] = deviceIter->second->deviceName;
          alarmInfo["Parentid"] = deviceIter->second->parentid;
          alarmInfo["msg_type"] = event.GetTypeString();
          alarmInfo["content"] = deviceIter->second->deviceTypeName + "_" + event.content;
          alarmInfo["timestamp"] = std::to_string(spotValue.timestamp);
          alarmInfo["snapshot"] = spotValue.value;
          alarmInfo["alarmnumber"] = "NO." + std::to_string(count) + "_" + std::to_string(spotValue.timestamp);
          alarmDatas.push_back(alarmInfo);
          alarmJson["alarms"] = alarmDatas;
          alarmJsonStrs.push_back(alarmJson.dump());
          count++;
        }
      }
      ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
      ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
    }
  }
  //没有需要更新的点本次不推送
  if (points.empty()) {
    return std::make_pair("", "");
  }
  deviceVal["points"] = points;
  data.push_back(deviceVal);
  resultJson["data"] = data;
  resVal = resultJson.dump();
  return std::make_pair(boardInfo->resource_id, resVal);
}

std::pair<std::string, std::string> ResourceMgr::UpdateSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                                                 const std::shared_ptr<std::vector<SpotValue>>& spotValues, std::vector<std::string>& alarmJsonStrs) {
  std::string resVal;
  std::lock_guard<std::mutex> guard(resourceMutex);
  auto deviceIter = ridThirdDevice.find(boardInfo->resource_id);
  if (deviceIter == ridThirdDevice.end()) {
    return std::make_pair(boardInfo->resource_id, "");
  }
  //更新快照
  for (auto& spotValue : *spotValues) {
    auto ridThirdSpotIter = ridThirdSpot.find(spotValue.resource_id);
    if (ridThirdSpotIter == ridThirdSpot.end()) {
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
        ridThirdSpot[spotValue.resource_id]->value = spotValue.value;
        ridThirdSpot[spotValue.resource_id]->timestamp = spotValue.timestamp;
      }

      //检查实时告警
      auto events = CheckAlarm(ridThirdSpot[spotValue.resource_id]);
      int count = 1;
      for (auto& event : events) {
        nlohmann::json alarmJson;
        nlohmann::json alarmDatas = nlohmann::json::array();
        nlohmann::json alarmInfo;
        alarmInfo["sn"] = sncode;
        alarmInfo["dcu_id"] = au02id;
        alarmInfo["device_name"] = deviceIter->second->deviceName;
        alarmInfo["subcategory_name"] = deviceIter->second->deviceTypeName;
        alarmInfo["device_type"] = deviceIter->second->thirdDeviceType;
        alarmInfo["room"] = roomName;
        alarmInfo["drawing_no"] = deviceIter->second->deviceName;
        alarmInfo["Parentid"] = deviceIter->second->parentid;
        alarmInfo["msg_type"] = event.GetTypeString();
        alarmInfo["content"] = deviceIter->second->deviceTypeName + "_" + event.content;
        alarmInfo["timestamp"] = std::to_string(spotValue.timestamp);
        alarmInfo["snapshot"] = spotValue.value;
        alarmInfo["alarmnumber"] = "NO." + std::to_string(count) + "_" + std::to_string(spotValue.timestamp);
        alarmDatas.push_back(alarmInfo);
        alarmJson["alarms"] = alarmDatas;
        alarmJsonStrs.push_back(alarmJson.dump());
        count++;
      }
    }

    //检查该设备是否到推送间隔
    auto timestampIter = timestampMap.find(boardInfo->resource_id);
    if (timestampIter == timestampMap.end()) {
      timestampMap.emplace(boardInfo->resource_id, 0);
    }
  }

  // //设备超过间隔就推送
  // if (boardInfo->timestamp - timestampMap[boardInfo->resource_id] >= pushInterval) {
  //   //更新推送时间
  //   timestampMap[boardInfo->resource_id] = boardInfo->timestamp;
  //   //设备信息相关
  //   nlohmann::json resultJson;
  //   nlohmann::json data = nlohmann::json::array();
  //   nlohmann::json deviceVal;
  //   deviceVal["sn"] = sncode;
  //   deviceVal["dcu_id"] = au02id;
  //   deviceVal["device_name"] = deviceIter->second->deviceName;
  //   deviceVal["subcategory_name"] = deviceIter->second->deviceTypeName;
  //   deviceVal["device_type"] = deviceIter->second->thirdDeviceType;
  //   deviceVal["room"] = roomName;
  //   deviceVal["drawing_no"] = deviceIter->second->deviceName;
  //   deviceVal["parentid"] = deviceIter->second->parentid;
  //   nlohmann::json points = nlohmann::json::array();

  //   auto iter = devRidThirdSpot.find(boardInfo->resource_id);
  //   if (iter == devRidThirdSpot.end()) {
  //     return std::make_pair(boardInfo->resource_id, "");
  //   }

  //   //打包测点数据
  //   for (auto spotPtr : iter->second) {
  //     if (spotPtr->timestamp <= 0) {
  //       continue;
  //     }
  //     nlohmann::json spotval;
  //     spotval["name"] = spotPtr->name;
  //     spotval["pointid"] = spotPtr->spotid;
  //     spotval["value"] = spotPtr->value;
  //     spotval["unit"] = spotPtr->unit;
  //     spotval["timestamp"] = std::to_string(spotPtr->timestamp);
  //     points.push_back(spotval);
  //   }
  //   deviceVal["points"] = points;
  //   data.push_back(deviceVal);
  //   resultJson["data"] = data;
  //   resVal = resultJson.dump();
  //   return std::make_pair(boardInfo->resource_id, resVal);
  // } else {
  //没到推送间隔不推送
  return std::make_pair(boardInfo->resource_id, "");
  // }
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
  deviceVal["sn"] = sncode;
  deviceVal["dcu_id"] = au02id;
  deviceVal["device_name"] = deviceIter->second->deviceName;
  deviceVal["subcategory_name"] = deviceIter->second->deviceTypeName;
  deviceVal["device_type"] = deviceIter->second->thirdDeviceType;
  deviceVal["room"] = roomName;
  deviceVal["drawing_no"] = deviceIter->second->deviceName;
  deviceVal["parentid"] = deviceIter->second->parentid;
  nlohmann::json points = nlohmann::json::array();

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
    spotval["name"] = spotPtr->name;
    spotval["pointid"] = spotPtr->spotid;
    spotval["value"] = spotPtr->value;
    spotval["unit"] = spotPtr->unit;
    spotval["timestamp"] = std::to_string(spotPtr->timestamp);
    points.push_back(spotval);
  }
  //防止刚启动无测点值更新时造成推送报文无测点信息
  if (points.empty()) {
    return std::make_pair(boardID, resVal);
  }
  deviceVal["points"] = points;
  data.push_back(deviceVal);
  resultJson["data"] = data;
  resVal = resultJson.dump();
  return std::make_pair(boardID, resVal);
  // } else {
  //   //没到推送间隔不推送
  //   return std::make_pair(boardInfo->resource_id, "");
  // }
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
    res = area + "/" + building + "/" + roomName + "/" + au02id + "/" +
          ThirdDeviceIter->second->thirdDeviceType + "/" + ThirdDeviceIter->second->deviceName + "/data";
    return res;
  }
}

std::string ResourceMgr::GetAU02InfoTopic() {
  return area + "/" + building + "/" + roomName + "/" + au02id + "/config";
}

std::string ResourceMgr::GetSNcode() {
  std::string res = "";
  GetSN(res);
  FileMgr::Trim(res);
  return res;
}

std::string ResourceMgr::GetAlarmTopic() {
  return area + "/" + building + "/" + roomName + "/" + au02id + "/ALARMS";
}

std::string ResourceMgr::CreatAU02InfoData() {
  nlohmann::json resultJson;
  nlohmann::json config = nlohmann::json::array();
  nlohmann::json au02Info;
  au02Info["sn"] = sncode;
  au02Info["dcu_id"] = au02id;
  au02Info["full_name"] = area + "_" + building + "_" + roomName;
  config.push_back(au02Info);
  resultJson["config"] = config;
  return resultJson.dump();
}

void ResourceMgr::PrintTopic() {
  for (auto& iter : ridThirdDevice) {
    std::string deviceTopic = GetDeviceDataTopicByRid(iter.first);
    Info("board: {} topic: {}", iter.first, deviceTopic);
  }
  Info("au02 config topic : {}", GetAU02InfoTopic());
  Info("au02 alarm topic: {}", GetAlarmTopic());
}

std::string ResourceMgr::CreatAlarmkeepAlive() {
  uint64_t timeNow = std::time(nullptr);
  nlohmann::json alarmJson;
  nlohmann::json alarmDatas = nlohmann::json::array();
  nlohmann::json alarmInfo;
  alarmInfo["sn"] = sncode;
  alarmInfo["dcu_id"] = au02id;
  alarmInfo["device_name"] = "null";
  alarmInfo["subcategory_name"] = "null";
  alarmInfo["device_type"] = "null";
  alarmInfo["room"] = roomName;
  alarmInfo["drawing_no"] = "null";
  alarmInfo["Parentid"] = "null";
  alarmInfo["msg_type"] = "3";
  alarmInfo["content"] = "心跳检测";
  alarmInfo["timestamp"] = std::to_string(timeNow);
  alarmInfo["snapshot"] = "null";
  alarmInfo["alarmnumber"] = "NO._" + std::to_string(timeNow);
  alarmDatas.push_back(alarmInfo);
  alarmJson["alarms"] = alarmDatas;
  return alarmJson.dump();
}

std::vector<AlarmRule> ResourceMgr::CreatAlarmRuleFromSpotInfo(const std::vector<std::string>& spotInfo) {
  std::vector<AlarmRule> res;
  size_t sizeofSpotInfo = spotInfo.size();
  if (sizeofSpotInfo < 10) {
    return res;
  }
  //测点映射占5个元素，后面每5个元素组成一组告警规则
  for (int i = 0; i < sizeofSpotInfo - 5; i = i + 5) {
    const std::string& alarmOperator = spotInfo[alarm_opreator + i];
    AlarmOperator op = AlarmRule::GetOperatorFromStr(alarmOperator);
    if (op == AlarmOperator::errorType) {
      continue;
    }
    float triggerValue_f, resumValue_f;

    if (!absl::SimpleAtof(spotInfo[trigger_value + i], &triggerValue_f)) {
      continue;
    }

    if (!absl::SimpleAtof(spotInfo[resum_value + i], &resumValue_f)) {
      continue;
    }
    res.push_back(AlarmRule(spotInfo[alarm_display + i], spotInfo[resum_display + i], op, triggerValue_f, resumValue_f));
  }
  return res;
}

std::vector<ThirdEvent> ResourceMgr::CheckAlarm(std::shared_ptr<ThirdSpotValue> spotValue) {
  std::vector<ThirdEvent> events;
  float val_f;
  if (!absl::SimpleAtof(spotValue->value, &val_f)) {
    return events;
  }

  for (auto& rule : spotValue->rules) {
    switch (rule.mOperator) {
      case AlarmOperator::bigger: {
        if (rule.status == ThirdEventType::trigger) {
          //检查是否恢复
          if (val_f < rule.resumValue) {
            rule.status = ThirdEventType::resume;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::resume;
            event.content = spotValue->name + "_" + "恢复值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        } else {
          //检查是否触发告警
          if (val_f > rule.triggerValue) {
            rule.status = ThirdEventType::trigger;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::trigger;
            event.content = spotValue->name + rule.alarmDisplay + "_" + "告警值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        }
        break;
      }
      case AlarmOperator::biggerOrEqual: {
        if (rule.status == ThirdEventType::trigger) {
          //检查是否恢复
          if (val_f <= rule.resumValue) {
            rule.status = ThirdEventType::resume;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::resume;
            event.content = spotValue->name + "_" + "恢复值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        } else {
          //检查是否触发告警
          if (val_f >= rule.triggerValue) {
            rule.status = ThirdEventType::trigger;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::trigger;
            event.content = spotValue->name + rule.alarmDisplay + "_" + "告警值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        }
        break;
      }
      case AlarmOperator::equal: {
        if (rule.status == ThirdEventType::trigger) {
          //检查是否恢复
          if (val_f != rule.resumValue) {
            rule.status = ThirdEventType::resume;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::resume;
            event.content = spotValue->name + "_" + "恢复值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        } else {
          //检查是否触发告警
          if (val_f == rule.triggerValue) {
            rule.status = ThirdEventType::trigger;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::trigger;
            event.content = spotValue->name + rule.alarmDisplay + "_" + "告警值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        }
        break;
      }
      case AlarmOperator::smaller: {
        if (rule.status == ThirdEventType::trigger) {
          //检查是否恢复
          if (val_f > rule.resumValue) {
            rule.status = ThirdEventType::resume;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::resume;
            event.content = spotValue->name + "_" + "恢复值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        } else {
          //检查是否触发告警
          if (val_f < rule.triggerValue) {
            rule.status = ThirdEventType::trigger;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::trigger;
            event.content = spotValue->name + rule.alarmDisplay + "_" + "告警值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        }
        break;
      }
      case AlarmOperator::smallerOrEqual: {
        if (rule.status == ThirdEventType::trigger) {
          //检查是否恢复
          if (val_f >= rule.resumValue) {
            rule.status = ThirdEventType::resume;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::resume;
            event.content = spotValue->name + "_" + "恢复值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        } else {
          //检查是否触发告警
          if (val_f <= rule.triggerValue) {
            rule.status = ThirdEventType::trigger;
            //状态改变构造事件
            ThirdEvent event;
            event.snapshot = spotValue->value;
            event.msgType = ThirdEventType::trigger;
            event.content = spotValue->name + rule.alarmDisplay + "_" + "告警值：" + spotValue->value;
            events.push_back(std::move(event));
          }
        }
        break;
      }

      default:
        break;
    }
  }
  return events;
};

int ResourceMgr::GetPushInterval() {
  return pushInterval;
}

}  // namespace xboard
}  // namespace xbrother