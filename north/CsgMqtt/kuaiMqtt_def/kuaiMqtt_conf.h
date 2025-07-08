#ifndef KUAIMQTT_CONF
#define KUAIMQTT_CONF
#include <iostream>
#include <string>
#include <vector>

#include "north/util/north_define.h"
struct KuaiMqttOption : public TNorthOption {
  int alarmKeepAlive;
  std::string area;
  std::string building;
  std::string room;
  std::string au02id;

  KuaiMqttOption() {
    sId = "";
    sName = "";
    sGuid = "";
    sIp = "";
    area = "";
    building = "";
    room = "";
    au02id = "";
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
  //比较是否相同
  bool Compare(const KuaiMqttOption& option) {
    if (option.area != area || option.building != building || option.room != room || option.au02id != au02id || option.sName != sName || option.sIp != sIp || option.port != port || option.sPassword != sPassword ||
        option.iPushInterval != iPushInterval || option.alarmKeepAlive != alarmKeepAlive) {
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

enum AlarmOperator {
  equal = 1,
  bigger = 2,
  biggerOrEqual = 3,
  smaller = 4,
  smallerOrEqual = 5,
  errorType = 6,
};

struct AlarmRule {
  std::string alarmDisplay;  //告警展示
  std::string resumDisplay;  //正常或恢复展示
  AlarmOperator mOperator;
  float triggerValue;     //触发告警值
  float resumValue;       //恢复告警值
  ThirdEventType status;  //告警状态，默认恢复
  AlarmRule(const std::string alarmDisplay_, const std::string& resumDisplay_, AlarmOperator operator_, float triggerValue_, float resumValue_)
      : alarmDisplay(alarmDisplay_), resumDisplay(resumDisplay_), mOperator(operator_), triggerValue(triggerValue_), resumValue(resumValue_) {
    status = ThirdEventType::resume;
  };
  static AlarmOperator GetOperatorFromStr(const std::string& str) {
    AlarmOperator op = AlarmOperator::errorType;
    if (str == "=") {
      op = AlarmOperator::equal;
    } else if (str == ">") {
      op = AlarmOperator::bigger;
    } else if (str == ">=") {
      op = AlarmOperator::biggerOrEqual;
    } else if (str == "<") {
      op = AlarmOperator::smaller;
    } else if (str == "<=") {
      op = AlarmOperator::smallerOrEqual;
    }
    return op;
  };
};

struct ThirdEvent {
  ThirdEventType msgType;   //事件类型
  std::string content;      //告警内容
  std::string snapshot;     //测点快照
  std::string alarmNumber;  //告警号
  ThirdEvent() {
    msgType = resume;
    content = "";
    snapshot = "";
    alarmNumber = "";
  };
  std::string GetTypeString() {
    if (msgType == ThirdEventType::trigger) {
      return "1";
    } else {
      return "2";
    }
  };
};

struct ThirdDevice {
  std::string thirdDeviceType;  //设备类型
  std::string deviceid;         //设备id
  std::string deviceName;       //设备名称
  std::string deviceTypeName;   //设备类型名称
  std::string parentid;         //上级设备id
  ThirdDevice() {
    parentid = "null";
  }
  ThirdDevice(const std::string& thirdDeviceType_, const std::string& deviceid_, const std::string& deviceName_,
              const std::string& deviceTypeName_, const std::string& parentid_)
      : thirdDeviceType(thirdDeviceType_), deviceid(deviceid_), deviceName(deviceName_), deviceTypeName(deviceTypeName_), parentid(parentid_) {}
};

//第三方测点
struct ThirdSpotValue {
  std::string resourceid;  // rid
  std::string name;    //名称
  std::string spotid;  //第三方测定id
  std::string value;   //当前值
  std::string unit;    //单位
  uint64_t timestamp;
  std::vector<AlarmRule> rules;  //告警规则
  ThirdSpotValue() {
    resourceid = "-1";
    name = "";
    spotid = "-1";
    value = "";
    unit = "";
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& rid_, const std::string& name_, const std::string& spotid_,
                 const std::string& unit_) : resourceid(rid_), name(name_), spotid(spotid_), unit(unit_) {
    value = -99999;
    timestamp = 0;
  }
  ThirdSpotValue(const std::string& rid_, const std::string& name_, const std::string& spotid_, const std::string& value_,
                 const std::string& unit_, uint64_t timestamp_) : resourceid(rid_), name(name_), spotid(spotid_), value(value_), unit(unit_), timestamp(timestamp_) {}
};

#endif