// 资源解析器，将资源表中的一组数据加载到map中
// 由具体的资源对象决定

#pragma once

#include <shared_mutex>

#include "resource_container.h"
#include "spot_cache.h"

namespace xbrother {
namespace xboard {

//设备测点信息处理，第一个类型参数为测点信息，第二个为设备信息
template <typename T, typename U>
class ResourceHandler {
 public:
  virtual ~ResourceHandler() = default;

  bool ParseRow(const DeviceProxy<std::vector<std::string>>& deviceSpots, SpotCache* spotCache) {
    std::lock_guard<std::shared_mutex> lock(m_resMtx);
    //不能保证同一个设备的测点都归在一组中(取决于点表顺序)
    auto& deviceSpotsResource = m_thirdDid2device[deviceSpots.thirdDid];
    deviceSpotsResource.thirdDid = deviceSpots.thirdDid;

    auto rowDataIt = deviceSpots.spotProxys.begin();
    //任意选取一行，得到设备信息
    const auto& rowData = rowDataIt->second.spotData;
    Row2TargetDevice(rowData, deviceSpotsResource.deviceData);

    //加载需要缓存的测点信息
    while (rowDataIt != deviceSpots.spotProxys.end()) {
      // TODO:如果已有该测点且不是相同rid，在spotCache中删除该测点以防止泄漏点
      SpotProxy<SpotResource<T>>& spotResource = deviceSpotsResource.spotProxys[rowDataIt->second.spid];
      Row2TargetSpot(rowData, spotResource.spotData.spotMessage);

      spotResource.spid = rowDataIt->second.spid;
      spotResource.resourceID = rowDataIt->second.resourceID;
      //关联测点值
      spotResource.spotData.spotValuePtr = spotCache->SetSpot(spotResource.resourceID);
      rowDataIt++;
    }
    return true;
  }

  //获取单个测点
  bool GetSpot(const std::string& thirdDid, const std::string& spid, ISpotContainer<T>& spotContainer) {
    SpotProxy<SpotResource<T>> targetSpot;
    {
      std::shared_lock<std::shared_mutex> locker(m_resMtx);
      if (!resource_getter::GetSpot(targetSpot, m_thirdDid2device, thirdDid, spid)) return false;
    }
    return spotContainer.LoadSpot(targetSpot);
  }

  //获取指定单个设备下的所有测点
  bool GetSpots(const std::string& thirdDid, ISpotsContainer<T>& spotsContainer) {
    std::shared_lock<std::shared_mutex> locker(m_resMtx);
    auto deviceIt = m_thirdDid2device.find(thirdDid);
    if (deviceIt == m_thirdDid2device.end()) return false;
    return spotsContainer.LoadSpots(deviceIt->second.spotProxys);
  }

  //获取指定单个设备下指定的部分测点，如果该SPID不存在，将返回空的测点
  bool GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
                ISpotsContainer<T>& spotsContainer) {
    std::shared_lock<std::shared_mutex> locker(m_resMtx);
    auto deviceIt = m_thirdDid2device.find(thirdDid);
    if (deviceIt == m_thirdDid2device.end()) return false;
    const auto& spots = deviceIt->second.spotProxys;
    std::unordered_map<std::string, SpotProxy<SpotResource<T>>> tempMap;
    for (const auto& spid : assignSpids) {
      auto spotIt = spots.find(spid);
      if (spotIt != spots.end()) {
        tempMap.emplace(spid, spotIt->second);
      } else {
        //不存在的测点,赋空
        tempMap.emplace(spid, SpotProxy<SpotResource<T>>());
      }
    }
    return spotsContainer.LoadSpots(tempMap);
  }

  //获取所有设备或所有测点
  bool GetAllResource(IAllResourceContainer<T, U>& allResContainer) {
    std::shared_lock<std::shared_mutex> locker(m_resMtx);
    return allResContainer.LoadAll(m_thirdDid2device);
  }

  //获取设备信息
  bool GetDevice(const std::string& thirdDid, IDeviceContainer<U>& deviceContainer) {
    std::shared_lock<std::shared_mutex> locker(m_resMtx);
    auto deviceIt = m_thirdDid2device.find(thirdDid);
    if (deviceIt == m_thirdDid2device.end()) return false;
    return deviceContainer.LoadDevice(deviceIt->second.deviceData);
  }

  bool Empty() {
    std::lock_guard<std::shared_mutex> locker(m_resMtx);
    return m_thirdDid2device.empty();
  }

  void Clear() {
    std::lock_guard<std::shared_mutex> locker(m_resMtx);
    m_thirdDid2device.clear();
  }

 protected:
  virtual void Row2TargetDevice(const std::vector<std::string>& rowData, U& deviceData) = 0;

  virtual void Row2TargetSpot(const std::vector<std::string>& rowData, T& spotData) = 0;

 private:
  //设备和测点信息
  std::unordered_map<std::string, DeviceProxy<SpotResource<T>, U>> m_thirdDid2device;
  std::shared_mutex m_resMtx;  //资源锁
};

}  // namespace xboard
}  // namespace xbrother