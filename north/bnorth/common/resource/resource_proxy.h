// 设备、测点值代理，提供SpotProxy和DeviceProxy模板来快速创建相关资源

#pragma once
#include <string>
#include <unordered_map>

namespace xbrother {
namespace xboard {

template <typename T>
struct SpotProxy {
  std::string spid;        //第三方测点ID
  std::string resourceID;  //本地测点resourceID
  T spotData;              //测点数据

  SpotProxy() = default;
  SpotProxy(const std::string& sid, const std::string& rid, const T& t) : spid(sid), resourceID(rid), spotData(t) {}
};

//注意第一个类型是测点的成员类型，第二个类型是设备的成员类型
template <typename T, typename U = void>
struct DeviceProxy {
  std::string thirdDid;                                      //第三方设备ID
  U deviceData;                                              //设备数据
  std::unordered_map<std::string, SpotProxy<T>> spotProxys;  //测点spid-SpotProxy
};

//不提供设备成员模板特化
template <typename T>
struct DeviceProxy<T, void> {
  std::string thirdDid;
  std::unordered_map<std::string, SpotProxy<T>> spotProxys;
};

namespace resource_setter {

// std::unordered_map<std::string, DeviceProxy<T, U>>的setter方法

//添加/设置设备属性，返回设备的迭代器
template <typename T, typename U = void>
typename std::unordered_map<std::string, DeviceProxy<T, U>>::iterator SetDeviceData(
    std::unordered_map<std::string, DeviceProxy<T, U>>& targetMap, const std::string& thirdDid, const U& deviceData) {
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

//添加/设置测点属性，返回测点的迭代器
// PS:如果设备需要属性但map中还没有，不应该先调用SetSpot()方法，这将会添加一个无属性的设备
template <typename T, typename U = void>
typename std::unordered_map<std::string, SpotProxy<T>>::iterator SetSpot(
    std::unordered_map<std::string, DeviceProxy<T, U>>& targetMap, const std::string& thirdDid, const std::string& spid,
    const std::string& rid, const T& spotData) {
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

//添加/设置测点属性，返回测点的迭代器
template <typename T>
typename std::unordered_map<std::string, SpotProxy<T>>::iterator SetSpot(
    std::unordered_map<std::string, DeviceProxy<T>>& targetMap, const std::string& thirdDid, const std::string& spid,
    const std::string& rid, const T& spotData) {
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

// std::unordered_map<std::string, DeviceProxy<T, U>>的getter方法

//
template <typename T, typename U = void>
bool GetDeviceData(U& result, const std::unordered_map<std::string, DeviceProxy<T, U>>& targetMap,
                   const std::string& thirdDid) {
  auto deviceIt = targetMap.find(thirdDid);
  if (deviceIt == targetMap.end()) return false;
  result = deviceIt->second.deviceData;
  return true;
}

template <typename T, typename U = void>
bool GetSpot(SpotProxy<T>& result, const std::unordered_map<std::string, DeviceProxy<T, U>>& targetMap,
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