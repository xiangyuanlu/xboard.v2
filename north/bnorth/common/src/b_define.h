#pragma once
/*
我方资源系统-运营商资源系统
设备resource_id/did----------thirdDid
测点resource_id/sid--------thirdSpid
*/
#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

enum class ValuePermission : int {
  Read = (1 << 0),
  Write = (1 << 1)  //可写/可控
};

struct StorageInfo {
  int period;
  float absoluteValue;
  float relativeValue;
};

struct AlarmInfo {
  std::string alarmOperator;
  float threshold;
  float hysteresis;
  int alarmLevel;
  int startDelay;
  int endDelay;
};

//测点节点
// PS:SpotValue中直接使用的字段：resource_id、status、value
//由于存在重名点，第三方测点-我方测点存在多对一的情况
struct SpotNode {
  std::string thirdDid;                  //第三方设备ID，唯一标识设备
  std::string thirdSpid;                 //第三方系统测点(类型)ID/序号，同一设备下唯一标识
  std::string thirdName;                 //第三方的测点名称
  std::string thirdType;                 //第三方的测点类型
  std::shared_ptr<SpotValue> spotValue;  //平台测点信息，resource_id不能唯一标识一个SpotNode
  int valueAccess;                       //值权限，基于ValuePermission
  StorageInfo storageInfo;               //存储信息
  AlarmInfo alarmInfo;                   //告警信息
};

//设备节点
// PS：由于存在虚拟点、重名点，thirdSpid2spot总是大于resourceID2spot
//访问粒度为整个设备，在外部加锁
struct DeviceNode {
  std::string thirdDid;    //第三方设备ID，唯一标识
  std::string resourceID;  //设备的resource_id，用于更新
  std::string thirdType;   //第三方设备类型
  std::string deviceType;  //设备类型，七段式如x.x.x.xx.xx.xx.x
  // std::string deviceID;//设备编码
  // std::string name;  //设备名称
  // 测点spid-spot用于第三方系统使用
  std::unordered_map<std::string, std::shared_ptr<SpotNode>> thirdSpid2spot;
  // 测点resourceID-spot用于更新值
  std::unordered_map<std::string, std::shared_ptr<SpotNode>> resourceID2spot;
};

//设备id-设备
using DeviceMap = std::unordered_map<std::string, std::shared_ptr<DeviceNode>>;
//同一类型的一组设备
using DeviceGroup = std::vector<std::shared_ptr<DeviceNode>>;

// FSU心跳信息
struct FSURunInfo {
  float cpu;
  float mem;
  float disk;
  std::string localtime;
};

// FSU注册信息
struct FUSRegisterInfo {
  std::string name;
  std::string pwd;
  std::string fsuId;
  std::string fsuIp;
  std::string fsuMac;
  std::string fsuVer;
  std::string siteId;
  std::string siteName;
  std::string roomId;
  std::string roomName;
};

//获取FSU心跳间隔时间
struct UpdateInterval {
  unsigned int interval;
};

}  // namespace xboard
}  // namespace xbrother