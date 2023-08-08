#pragma once

#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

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

struct ResourceData {
  std::string SUID;
  std::string deviceID;
  std::string SPID;
  std::string SPType;
  std::string SPName;
  std::string SpNiceName;
  std::string deviceName;
  std::string resourceID;
  std::string operators;
  std::string optionID;
  std::string alarmLevel;
  std::string alarmThreshold;
  std::string startDelay;
  std::string endDelay;
  std::string period;
  std::string absoluteVal;
  std::string relativeVal;
  std::string hysteresis;
  std::string SignalID;
  std::string NMAlarmID;  //告警编号
  std::string ReftTime;   //存储参考时间
};

}  // namespace xboard
}  // namespace xbrother