#include <spot_value_manager.h>
#include <cstring>
#include <chrono>
#include <spdlog/fmt/fmt.h>
#include "log/log.h"

SpotValueManager::SpotValueManager() {}

SpotValueManager::~SpotValueManager() {}

// 辅助函数：从resource_id提取设备ID (格式通常为: deviceId_spotId 或 deviceId_xxx_spotId)
std::string SpotValueManager::extractDeviceId(const std::string& resourceId) const {
  if (resourceId.empty()) return "";
  
  // 查找第二个下划线的位置，设备ID格式通常为：0_1_xxx 或 device_001_xxx
  size_t firstUnderscore = resourceId.find('_');
  if (firstUnderscore == std::string::npos) {
    return resourceId; // 没有下划线，整个字符串就是设备ID
  }
  
  size_t secondUnderscore = resourceId.find('_', firstUnderscore + 1);
  if (secondUnderscore == std::string::npos) {
    return resourceId; // 只有一个下划线，整个字符串就是设备ID
  }
  
  // 返回前两段作为设备ID：0_1
  return resourceId.substr(0, secondUnderscore);
}

int SpotValueManager::AddValue(const SpotValue& boardVal,
                               const std::vector<SpotValue>& valList,
                               bool isContorl) {
  if (boardVal.resource_id.empty()) return 0;
  
  // 提取设备ID
  std::string deviceId = extractDeviceId(boardVal.resource_id);
  if (deviceId.empty()) return 0;
  
  // 获取当前时间戳
  auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  
  DeviceData* deviceData = nullptr;
  
  // 1. 先尝试获取已存在的设备数据（读锁）
  {
    std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
    auto it = deviceMap_.find(deviceId);
    if (it != deviceMap_.end()) {
      deviceData = it->second.get();
    }
  }
  
  // 2. 如果设备不存在，创建新设备（写锁）
  if (deviceData == nullptr) {
    std::unique_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
    // 双重检查，防止并发创建
    auto it = deviceMap_.find(deviceId);
    if (it == deviceMap_.end()) {
      deviceMap_[deviceId] = std::make_unique<DeviceData>();
    }
    deviceData = deviceMap_[deviceId].get();
  }
  
  // 3. 更新设备数据（只锁定该设备，不影响其他设备）
  {
    std::unique_lock<std::shared_mutex> deviceLock(deviceData->mtx);
    
    // 更新设备状态值
    deviceData->boardValue = boardVal;
    deviceData->lastUpdateTime = now;
    
    // 批量更新该设备的测点数据
    for (const auto& sv : valList) {
      deviceData->spotMap[sv.resource_id] = sv;
    }
    
    // 如果boardVal也在spotMap中，也要更新
    if (!valList.empty() || !boardVal.resource_id.empty()) {
      deviceData->spotMap[boardVal.resource_id] = boardVal;
    }
  }
  auto timeStart_cost = std::chrono::system_clock::now();
  // 4. 在锁外执行回调，避免在锁内执行耗时操作
  if (spotChangedHandler_ != nullptr && isContorl) {
    spotChangedHandler_(boardVal, valList);
  }
  auto timeEnd_cost = std::chrono::system_clock::now();
  auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(timeEnd_cost - timeStart_cost);
  auto testCost = diff.count();
  Debug("add value to queue, cost {} ms", testCost);
  return 0;
}

int SpotValueManager::AddSpotChangedHandler(SpotChangedHandler handler) {
  spotChangedHandler_ = handler;

  return 0;
}

int SpotValueManager::RemoveValue(const std::string& resourceId) {
  if (resourceId.empty()) return 0;
  
  std::string deviceId = extractDeviceId(resourceId);
  if (deviceId.empty()) return 0;
  
  // 如果是删除整个设备
  if (deviceId == resourceId) {
    std::unique_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
    deviceMap_.erase(deviceId);
    return 0;
  }
  
  // 删除设备下的特定测点
  {
    std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
    auto it = deviceMap_.find(deviceId);
    if (it != deviceMap_.end()) {
      std::unique_lock<std::shared_mutex> spotLock(it->second->mtx);
      
      // 删除以resourceId为前缀的所有测点
      for (auto spotIt = it->second->spotMap.begin(); spotIt != it->second->spotMap.end();) {
        if (std::strncmp(spotIt->first.c_str(), resourceId.c_str(), resourceId.size()) == 0) {
          spotIt = it->second->spotMap.erase(spotIt);
        } else {
          ++spotIt;
        }
      }
    }
  }
  
  return 0;
}

int SpotValueManager::GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values) {
  values.clear();
  if (ids.empty()) return 0;
  
  values.reserve(ids.size());
  
  // 按设备分组请求的测点ID，实现并行读取
  std::unordered_map<std::string, std::vector<std::string>> deviceToSpots;
  for (const auto& id : ids) {
    std::string deviceId = extractDeviceId(id);
    if (!deviceId.empty()) {
      deviceToSpots[deviceId].push_back(id);
    }
  }
  
  // 并行读取各个设备的数据
  std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
  
  for (const auto& [deviceId, spotIds] : deviceToSpots) {
    auto deviceIt = deviceMap_.find(deviceId);
    if (deviceIt != deviceMap_.end()) {
      // 只锁定当前设备，不影响其他设备的并发读取
      std::shared_lock<std::shared_mutex> spotLock(deviceIt->second->mtx);
      
      for (const auto& spotId : spotIds) {
        auto spotIt = deviceIt->second->spotMap.find(spotId);
        if (spotIt != deviceIt->second->spotMap.end()) {
          values.push_back(spotIt->second);
        }
      }
    }
  }
  
  return 0;
}

// 获取指定设备的测点数量
int SpotValueManager::GetDeviceSpotCount(const std::string& deviceId) const {
  if (deviceId.empty()) return 0;
  
  std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
  auto it = deviceMap_.find(deviceId);
  if (it != deviceMap_.end()) {
    std::shared_lock<std::shared_mutex> spotLock(it->second->mtx);
    return static_cast<int>(it->second->spotMap.size());
  }
  
  return 0;
}

// 获取所有设备ID列表
std::vector<std::string> SpotValueManager::GetAllDeviceIds() const {
  std::vector<std::string> deviceIds;
  
  std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
  deviceIds.reserve(deviceMap_.size());
  
  for (const auto& [deviceId, deviceData] : deviceMap_) {
    deviceIds.push_back(deviceId);
  }
  
  return deviceIds;
}

// 获取设备总数
int SpotValueManager::GetTotalDeviceCount() const {
  std::shared_lock<std::shared_mutex> deviceLock(deviceMapMtx_);
  return static_cast<int>(deviceMap_.size());
}