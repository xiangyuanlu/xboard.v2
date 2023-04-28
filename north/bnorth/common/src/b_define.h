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

//信号辆枚举
enum class EnumType {
  DO = 1,  //遥控
  AO = 2,  //遥调
  AI = 3,  //遥测
  DI = 4,  //要信
};

//告警等级
enum class EnumLevel {
  NOALARM = 0,   //无告警
  CRITICAL = 1,  //一级告警
  MAJOR = 2,     //二级告警
  MINOR = 3,     //三级告警
  HINT = 4       //四级告警
};

//告警标志
enum class EnumFlag {
  BEGIN = 1,  //开始
  END = 2     //结束
};

//报文结果
enum class EnumResult { FAILURE = 0, SUCCRSS = 1 };

//信号状态
enum class EnumState { NOALARM = 0, INVALD = 1 };

struct TSignalMeasurementID {
  std::string ID;  //监控点ID
  int signalNum;   //同设备类型监控点顺序号
};

//信号数据存储规则
struct TStorageRule {
  TSignalMeasurementID tsignalID;  //设备采集点标识
  EnumType type;                   //数据类型
  float absoluteVal;               //绝对值阈值
  float relatuveVal;               //百分比阈值
  float storageInterval;           //存储时间间隔（单位：分钟）
  std::string storageReftime;      //存储参考时间  YYYY-MM-DD hh:mm:ss
};

struct TAlarm {
  std::string serialNo;            //告警序号
  std::string nmAlarmID;           //网管告警编号（告警标准化编号）
  std::string deviceID;            //设备ID
  TSignalMeasurementID tsignalID;  //设备采集点标识
  std::string alarmTime;           //告警时间
  EnumLevel alarmLevel;            //告警等级
  EnumFlag alarmFlag;              //告警标志
  std::string alarmDesc;           //告警描述
  float eventValue;                //告警触发值
  std::string alarmRemark;         //预留字段
};

struct TSignal {
  TSignalMeasurementID tsignalID;  //设备采集点标识
  std::string signalName;          //信号名称
  EnumType type;                   //数据类型
  float threshold;                 //门限制
  EnumLevel alarmLevel;            //告警等级
  std::string nmAlarmID;           //网管告警编号
};

struct TDevConf {
  std::string deviceID;          //设备ID
  std::string deviceName;        //设备名称
  std::string siteName;          //所属站点名称
  std::string siteID;            //所属站点编号
  std::string roomID;            // FSU物理机房编号
  std::string roomName;          //设备所在机房名称
  std::string deviceType;        //设备类型（按动环标准化定义）
  std::string deviceSubType;     //设备子类型（按动环标准化定义）
  std::string model;             //设备型号
  std::string brand;             //设备品牌
  float ratedCapacity;           //额定；容量
  std::string version;           //版本
  std::string beginRunTime;      //启动时间
  std::string devDesc;           //设备信息描述
  std::vector<TSignal> signals;  //一个或多个监控点信息
  std::string confRemark;        //预留字段
};

struct TThreshold {
  TSignalMeasurementID tsignalID;  //设备采集点标识
  EnumType type;                   //数据类型
  float threshold;                 //阈值
  EnumLevel alarmLevel;            //告警等级
  std::string nmAlarmID;           //网管告警编号
};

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