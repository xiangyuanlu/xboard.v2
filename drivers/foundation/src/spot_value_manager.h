

#pragma once

#include <functional>
#include <list>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "spot_value.h"

using SpotChangedHandler = std::function<void(const SpotValue& brd, const std::vector<SpotValue>& spots)>;

class SpotValueManager {
 public:
  int AddValue(const SpotValue& boardVal, const std::vector<SpotValue>& valList,
               bool isContorl = true);
  int AddSpotChangedHandler(SpotChangedHandler handler);
  int RemoveValue(const std::string& resourceId);

  int GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);
  
  // 新增功能：获取设备级别的统计信息
  int GetDeviceSpotCount(const std::string& deviceId) const;
  std::vector<std::string> GetAllDeviceIds() const;
  int GetTotalDeviceCount() const;

 private:
  // 设备数据结构：每个设备独立的锁和测点map
  struct DeviceData {
    mutable std::shared_mutex mtx;                          // 设备级别的锁
    std::unordered_map<std::string, SpotValue> spotMap;     // 该设备的所有测点
    SpotValue boardValue;                                   // 设备状态值
    uint64_t lastUpdateTime = 0;                           // 最后更新时间
    
    DeviceData() = default;
    // 禁用拷贝构造和赋值，避免锁的拷贝问题
    DeviceData(const DeviceData&) = delete;
    DeviceData& operator=(const DeviceData&) = delete;
    // 允许移动构造
    DeviceData(DeviceData&&) = default;
    DeviceData& operator=(DeviceData&&) = default;
  };

  SpotChangedHandler spotChangedHandler_;
  
  // 第一级：设备级别的map，key为设备ID
  mutable std::shared_mutex deviceMapMtx_;
  std::unordered_map<std::string, std::unique_ptr<DeviceData>> deviceMap_;
  
  // 辅助函数：从resource_id提取设备ID
  std::string extractDeviceId(const std::string& resourceId) const;

 private:
  SpotValueManager();

  ~SpotValueManager();

  SpotValueManager(const SpotValueManager&) = delete;

  SpotValueManager& operator=(const SpotValueManager&) = delete;

 public:
  static SpotValueManager& Instance() {
    static SpotValueManager mgr;
    return mgr;
  }
};