#pragma once

//为使资源管理适配任意设备、测点数据的结构体，使用基类容器交互。
// Load：传入数据源对象，在实现中转换成子类目标对象

#include "resource_proxy.h"
#include "spot_resource.h"

namespace xbrother {
namespace xboard {

//用于获取指定的设备(只包含设备信息)
template <typename U>
class IDeviceContainer {
 public:
  //设备还有一个thirdDid，由于查询时已经提前知道，自行填充
  virtual bool LoadDevice(const U& deviceResource) = 0;
};

//用于获取指定的单个测点
template <typename T>
class ISpotContainer {
 public:
  virtual bool LoadSpot(const SpotProxy<SpotResource<T>>& spotNode) = 0;
};

//用于获取指定设备的一批测点
template <typename T>
class ISpotsContainer {
 public:
  virtual bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<T>>>& spotNodes) = 0;
};

//用于指定设备及其所有测点信息
template <typename T, typename U>
class IResourceContainer {
 public:
  virtual bool LoadDeviceSpots(const DeviceProxy<SpotResource<T>, U>& node) = 0;
};

//用于获取所有设备/所有测点
template <typename T, typename U>
class IAllResourceContainer {
 public:
  virtual bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<T>, U>>& nodes) = 0;
};

}  // namespace xboard
}  // namespace xbrother