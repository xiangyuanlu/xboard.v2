#ifndef KUAIMQTT_CONF
#define KUAIMQTT_CONF
#include <string>

#include "north/util/north_define.h"
struct KuaiMqttOption : public TNorthOption {
  int alarmKeepAlive;

  KuaiMqttOption() {
    sId = "";
    sName = "";
    sGuid = "";
    sIp = "";
    port = -1;
    needBreakCache = 0;
    dMaxCache = 0;
    needTimingPush = 0;
    iPushInterval = 0;
    isStandard = true;
    keepAlive = 10;
    alarmKeepAlive = 10;
  }
  std::string ToString() {
    std::string res = "ip:" + sIp;
    res = res + " port:" + std::to_string(port) + " pushInterval:" + std::to_string(iPushInterval) + " alarmKeepAlive:" + std::to_string(alarmKeepAlive);
    return res;
  }
};

enum ThirdEventType {
  trigger = 1,
  resume = 2,
};

struct ThirdDevice {
  std::string thirdDeviceType;  //设备类型
  std::string deviceid;         //设备id
  std::string deviceName;       //设备名称
  std::string deviceTypeName;   //设备类型名称
  std::string parentid;         //上级设备id
  ThirdDevice() {}
  ThirdDevice(const std::string& thirdDeviceType_, const std::string& deviceid_, const std::string& deviceName_,
              const std::string& deviceTypeName_, const std::string& parentid_)
      : thirdDeviceType(thirdDeviceType_), deviceid(deviceid_), deviceName(deviceName_), deviceTypeName(deviceTypeName_), parentid(parentid_) {}
};

//第三方测点
struct ThirdSpotValue {
  std::string name;    //名称
  std::string spotid;  //第三方测定id
  std::string value;   //当前值
  std::string unit;    //单位
  uint64_t timestamp;
  ThirdSpotValue() {
    name = "";
    spotid = "-1";
    value = "";
    unit = "";
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& name_, const std::string& spotid_,
                 const std::string& unit_) : name(name_), spotid(spotid_), unit(unit_) {
    value = -99999;
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& name_, const std::string& spotid_, const std::string& value_,
                 const std::string& unit_, uint64_t timestamp_) : name(name_), spotid(spotid_), value(value_), unit(unit_), timestamp(timestamp_) {}
};

struct ThirdEvent {
  ThirdEventType msgType;   //事件类型
  std::string content;      //告警内容
  std::string snapshot;     //测点快照
  std::string alarmNumber;  //告警号
};

#endif