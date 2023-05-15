
#include "resource_proxy.h"

namespace xbrother {
namespace xboard {

namespace resource_setter {

template <typename T, typename U = T>
typename std::unordered_map<std::string_view, DeviceProxy<T, U>>::iterator SetDeviceData(
    std::unordered_map<std::string_view, DeviceProxy<T, U>>& targetMap, const std::string& thirdDid,
    const U& deviceData) {
  DeviceProxy<T, U>* targetDeviceProxy;
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) {
    DeviceProxy<T, U> deviceProxy;
    deviceProxy.thirdDid = thirdDid;
    deviceIt = targetMap.emplace(thirdDid, deviceProxy).first;
  }
  deviceIt->second.deviceData = deviceData;
  return deviceIt;
}

template <typename T, typename U = T>
typename std::unordered_map<std::string_view, SpotProxy<T>>::iterator SetSpot(
    std::unordered_map<std::string_view, DeviceProxy<T, U>>& targetMap, const std::string& thirdDid,
    const std::string& spid, const std::string& rid, const T& spotData) {
  DeviceProxy<T, U>* targetDeviceProxy;
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) {
    DeviceProxy<T, U> deviceProxy;
    deviceProxy.thirdDid = thirdDid;
    targetMap[thirdDid] = deviceProxy;
  }
  targetDeviceProxy = &targetMap[thirdDid];
  SpotProxy spotProxy(spid, rid, spotData);
  auto spotIt = targetDeviceProxy->spotProxys.find(spid);
  if (spotIt == targetDeviceProxy->spotProxys.end()) {
    spotIt = targetDeviceProxy->spotProxys.emplace(spid, spotProxy);
  } else {
    spotIt->second = spotProxy;
  }
  return spotIt;
}

template <typename T>
typename std::unordered_map<std::string_view, SpotProxy<T>>::iterator SetSpot(
    std::unordered_map<std::string_view, DeviceProxy<T>>& targetMap, const std::string& thirdDid,
    const std::string& spid, const std::string& rid, const T& spotData) {
  DeviceProxy<T>* targetDeviceProxy;
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) {
    DeviceProxy<T> deviceProxy;
    deviceProxy.thirdDid = thirdDid;
    targetMap[thirdDid] = deviceProxy;
  }
  targetDeviceProxy = &targetMap[thirdDid];
  SpotProxy<T> spotProxy(spid, rid, spotData);
  auto spotIt = targetDeviceProxy->spotProxys.find(spid);
  if (spotIt == targetDeviceProxy->spotProxys.end()) {
    spotIt = targetDeviceProxy->spotProxys.emplace(spid, spotProxy);
  } else {
    spotIt->second = spotProxy;
  }
  return spotIt;
}

}  // namespace resource_setter

namespace resource_getter {

template <typename T, typename U = T>
bool GetDeviceData(U& result, const std::unordered_map<std::string_view, DeviceProxy<T, U>>& targetMap,
                   const std::string& thirdDid) {
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) return false;
  result = deviceIt->second.deviceData;
  return true;
}

template <typename T, typename U = T>
bool GetSpot(SpotProxy<T>& result, const std::unordered_map<std::string_view, DeviceProxy<T, U>>& targetMap,
             const std::string& thirdDid, const std::string& spid) {
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) return false;
  auto spotIt = deviceIt->second.spotProxys.find(spid);
  if (spotIt == deviceIt->second.spotProxys.end()) return false;
  result = spotIt->second;
  return true;
}

}  // namespace resource_getter

}  // namespace xboard
}  // namespace xbrother