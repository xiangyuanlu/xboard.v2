#ifndef CSGMQTT_CONF
#define CSGMQTT_CONF
#include <iostream>
#include <string>
#include <vector>

#include "north/util/north_define.h"
struct CsgMqttOption : public TNorthOption {
  std::string au02id;

  CsgMqttOption() {
    sId = "";
    sName = "";
    sGuid = "";
    sIp = "";
    au02id = "";
    port = -1;
    needBreakCache = 0;
    dMaxCache = 0;
    needTimingPush = 0;
    iPushInterval = 0;
    isStandard = true;
    keepAlive = 10;
  }
  std::string ToString() {
    std::string res = "ip:" + sIp;
    res = res + " port:" + std::to_string(port) + " pushInterval:" + std::to_string(iPushInterval);
    return res;
  }
  //比较是否相同
  bool Compare(const CsgMqttOption& option) {
    if (option.au02id != au02id || option.sIp != sIp || option.port != port || option.sPassword != sPassword ||
        option.iPushInterval != iPushInterval) {
      return false;
    } else {
      return true;
    }
  }
};

enum ThirdEventType {
  trigger = 1,
  resume = 2,
};

struct ThirdDevice {
  std::string resourceid;
  std::string deviceid; // 第三方id
  std::string deviceName;
  std::string thirdDeviceType;
  std::string deviceTypeName;
};

//第三方测点
struct ThirdSpotValue {
  std::string resourceid;  // rid
  std::string device;    //名称
  std::string spotid;  //第三方测定id
  std::string value;   //当前值
  uint64_t timestamp;
  std::string name;
  ThirdSpotValue() {
    resourceid = "-1";
    spotid = "-1";
    value = "";
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& rid_, const std::string& spotid_) : resourceid(rid_), spotid(spotid_) {
    value = -99999;
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& rid_, const std::string& spotid_, const std::string& value_, uint64_t timestamp_) : resourceid(rid_), spotid(spotid_), value(value_), timestamp(timestamp_) {}
};

#endif
