// 资源处理器，直接管理全局资源数据
// 与基类container、editor交互，以实现不同对象之间的转化

#pragma once

#include <functional>
#include <shared_mutex>

#include "resource_container.h"
#include "resource_editor.h"
#include "spot_cache.h"

namespace xbrother {
namespace xboard {

//设备测点信息处理，第一个类型参数为测点信息，第二个为设备信息
template <typename T, typename U>
class ResourceHandler {
 public:
  virtual ~ResourceHandler() = default;

  bool ParseGroup(const DeviceProxy<std::vector<std::string>>& deviceSpots, SpotCache* spotCache);

  //获取单个测点
  bool GetSpot(const std::string& thirdDid, const std::string& spid, ISpotContainer<T>& spotContainer);

  //更新单个测点，若还没有设备信息，先添加测点时返回false
  bool SetSpot(const std::string& thirdDid, const std::string& spid, ISpotEditor<T>& spotEditor);

  // TODO:批量更新测点

  //获取指定单个设备下的所有测点
  bool GetSpots(const std::string& thirdDid, ISpotsContainer<T>& spotsContainer);

  //获取指定单个设备下指定的部分测点，如果该SPID不存在，将返回空的测点
  bool GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
                ISpotsContainer<T>& spotsContainer);

  //获取指定设备的所有信息
  bool GetDeviceSpots(const std::string& thirdDid, IResourceContainer<T, U>& singleResContainer);

  //获取所有设备或所有测点，或自定义读取方法的情况
  bool GetAllResource(IAllResourceContainer<T, U>& allResContainer);

  //获取设备信息
  bool GetDevice(const std::string& thirdDid, IDeviceContainer<U>& deviceContainer);

  //更新设备以及其所有测点信息
  bool SetDevice(const std::string& thirdDid, IDeviceEditor<T, U>& deviceEditor);

  bool Empty();

  void Clear();

 protected:
  virtual void Row2TargetDevice(const std::vector<std::string>& rowData, U& deviceData) = 0;

  virtual void Row2TargetSpot(const std::vector<std::string>& rowData, T& spotData) = 0;

  virtual void OnDeviceUpdated(const DeviceProxy<SpotResource<T>, U>& deviceNode) {}

  virtual void OnSpotUpdated(const std::string& thirdDid, const U& deviceAttr,
                             const SpotProxy<SpotResource<T>>& spotNode) {}

 protected:
  //设备和测点信息
  std::unordered_map<std::string, DeviceProxy<SpotResource<T>, U>> m_thirdDid2device;
  std::shared_mutex m_resMtx;  //资源锁
};

//解析并添加一组资源
template <typename T, typename U>
bool ResourceHandler<T, U>::ParseGroup(const DeviceProxy<std::vector<std::string>>& deviceSpots, SpotCache* spotCache) {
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
    Row2TargetSpot(rowDataIt->second.spotData, spotResource.spotData.spotMessage);

    spotResource.spid = rowDataIt->second.spid;
    spotResource.resourceID = rowDataIt->second.resourceID;
    //关联测点值
    spotResource.spotData.spotValuePtr = spotCache->SetSpot(spotResource.resourceID);
    rowDataIt++;
  }
  return true;
}

//获取单个测点
template <typename T, typename U>
bool ResourceHandler<T, U>::GetSpot(const std::string& thirdDid, const std::string& spid,
                                    ISpotContainer<T>& spotContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  auto spotIt = deviceIt->second.spotProxys.find(spid);
  if (spotIt == deviceIt->second.spotProxys.end()) return false;
  return spotContainer.LoadSpot(spotIt->second);
}

//设置单个测点，若还没有设备信息，先添加测点时返回false
template <typename T, typename U>
bool ResourceHandler<T, U>::SetSpot(const std::string& thirdDid, const std::string& spid, ISpotEditor<T>& spotEditor) {
  std::lock_guard<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  auto& spot = deviceIt->second.spotProxys[spid];
  auto& spotResource = spot.spotData;
  spotEditor.SetSpot(spotResource);

  OnSpotUpdated(thirdDid, deviceIt->second.deviceData, spot);
  return true;
}

//获取指定单个设备下的所有测点
template <typename T, typename U>
bool ResourceHandler<T, U>::GetSpots(const std::string& thirdDid, ISpotsContainer<T>& spotsContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return spotsContainer.LoadSpots(deviceIt->second.spotProxys);
}

//获取指定单个设备下指定的部分测点，如果该SPID不存在，将返回空的测点
template <typename T, typename U>
bool ResourceHandler<T, U>::GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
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

template <typename T, typename U>
bool ResourceHandler<T, U>::GetDeviceSpots(const std::string& thirdDid, IResourceContainer<T, U>& singleResContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return singleResContainer.LoadDeviceSpots(deviceIt->second);
}

//获取所有设备或所有测点，或自定义读取方法的情况
template <typename T, typename U>
bool ResourceHandler<T, U>::GetAllResource(IAllResourceContainer<T, U>& allResContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  return allResContainer.LoadAll(m_thirdDid2device);
}

//获取设备信息
template <typename T, typename U>
bool ResourceHandler<T, U>::GetDevice(const std::string& thirdDid, IDeviceContainer<U>& deviceContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return deviceContainer.LoadDevice(deviceIt->second.deviceData);
}

//更新设备以及其所有测点信息
template <typename T, typename U>
bool ResourceHandler<T, U>::SetDevice(const std::string& thirdDid, IDeviceEditor<T, U>& deviceEditor) {
  std::lock_guard<std::shared_mutex> locker(m_resMtx);
  auto& device = m_thirdDid2device[thirdDid];
  deviceEditor.SetDevice(device);

  OnDeviceUpdated(device);
  return true;
}

template <typename T, typename U>
bool ResourceHandler<T, U>::Empty() {
  std::lock_guard<std::shared_mutex> locker(m_resMtx);
  return m_thirdDid2device.empty();
}

template <typename T, typename U>
void ResourceHandler<T, U>::Clear() {
  std::lock_guard<std::shared_mutex> locker(m_resMtx);
  m_thirdDid2device.clear();
}

}  // namespace xboard
}  // namespace xbrother