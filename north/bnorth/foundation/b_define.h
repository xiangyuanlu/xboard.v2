#pragma once
/*
我方资源系统-运营商资源系统
设备resource_id----------device_id
——测点resource_id--------sid
*/
#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

//读写权限
enum ValueAccess : char { VRead = 'r', VWrite = 'w', VReadWrite = 'x' };

//测点节点
struct SpotNode {
  //由于第三方并不直接使用resource_id，使用resourceID而不是测点序号来映射第三方sid更便捷
  std::string resourceID;
  //第三方系统测点(类型)ID
  std::string thirdID;
  //告警点ID
  std::string alarmID;
  //测点名称
  std::string name;
  //值，不需要明确知道值类型
  std::string value;
  XbrotherStatus status;        //值状态，关系到系统
  XbrotherValueType valueType;  //值类型，一般只用于显示
  ValueAccess valueAccess;      //读写权限
};

//设备节点
// PS：由于存在虚拟点，sid2spot和resourceID2spot可能大小不一
//访问粒度为整个设备，在外部加锁
struct DeviceNode {
  //设备的resource_id
  std::string resourceID;
  //设备编码
  std::string deviceID;
  //第三方设备序号
  std::string thirdIndex;
  //第三方设备(类型)ID
  std::string thirdID;
  //设备名称
  std::string name;
  //设备类型
  std::string deviceType;
  // sid-spot用于第三方系统使用
  std::unordered_map<std::string, std::shared_ptr<SpotNode>> sid2spot;
  // resourceID-spot用于更新值
  std::unordered_map<std::string, std::shared_ptr<SpotNode>> resourceID2spot;
};

//同一类型的设备，设备序号/标识-设备
using DeviceGroup =
    std::unordered_map<std::string, std::shared_ptr<DeviceNode>>;

}  // namespace xboard
}  // namespace xbrother