#pragma once

//为使资源管理适配任意设备、测点数据的结构体，使用【一次性】容器交互。
// Load：传入数据源vector，获取全局索引器，在实现中转换成目标对象并缓存
// 自行添加和实现容器的Get方法，获取数据(建议直接使用右值转移缓存对象所有权
// PS：注意内存管理，原则上在Load方法以外，其他地方不允许再使用到传入对象

#include "pkg/boarddef/spot_value.h"
#include "resource_proxy.h"

namespace xbrother {
namespace xboard {

//测点信息是一个字符串信息数组和测点值指针
struct SpotResource {
  std::vector<std::string> spotMessage;     //测点信息
  std::shared_ptr<SpotValue> spotValuePtr;  //测点值
};

//设备信息是一个字符串信息数组
using DeviceResource = std::vector<std::string>;  //设备信息

//用于获取指定的设备
class IDeviceContainer {
 public:
  //设备还有一个thirdDid，由于查询时已经提前知道，自行填充
  virtual bool Load(const DeviceResource& deviceResource) = 0;
};

//用于获取指定的单个测点
class ISpotContainer {
 public:
  virtual bool Load(const SpotProxy<SpotResource>& spotNode) = 0;
};

//用于获取指定设备的一批测点
class ISpotsContainer {
 public:
  virtual bool Load(const std::unordered_map<std::string, SpotProxy<SpotResource>>& spotNodes) = 0;
};

//用于获取所有设备/所有测点
class IAllResourceContainer {
 public:
  virtual bool Load(const std::unordered_map<std::string, DeviceProxy<SpotResource, DeviceResource>>& nodes) = 0;
};

}  // namespace xboard
}  // namespace xbrother