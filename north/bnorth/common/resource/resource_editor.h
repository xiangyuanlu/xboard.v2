#pragma once

//为使资源管理适配任意设备、测点数据的结构体，使用基类编辑器交互。
// Set：在实现中将子类对象赋值给全局资源对象

#include "resource_proxy.h"
#include "spot_resource.h"

namespace xbrother {
namespace xboard {

//用于设置指定的设备
template <typename T, typename U>
class IDeviceEditor {
 public:
  virtual void SetDevice(DeviceProxy<SpotResource<T>, U>& deviceNode) = 0;
};

//用于设置指定的测点
template <typename T>
class ISpotEditor {
 public:
  virtual void SetSpot(SpotResource<T>& spotResource) = 0;
};

}  // namespace xboard
}  // namespace xbrother