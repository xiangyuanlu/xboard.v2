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

}  // namespace xboard
}  // namespace xbrother