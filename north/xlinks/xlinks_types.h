#pragma once

#include <string>

namespace xbrother {
namespace xboard {

// xlinks 北向配置选项
struct TNorthOption {
  std::string sId;        // Xnorth内部标识唯一ID
  std::string sName;      // 实例名称
  std::string sGuid;      // 设备序列号（用于xlinks平台标识）
  std::string sPassword;  // 密码

  std::string sIp;  // xlinks服务器IP
  int port;         // xlinks服务器端口

  int needBreakCache;   // 是否需要断点续传
  double dMaxCache;     // 最大缓存大小(MB)
  int needTimingPush;   // 是否需要定时推送
  int iPushInterval;    // 推送间隔(秒)
  bool isStandard;      // 是否标准模式
  int keepAlive;        // 心跳间隔(秒)

  TNorthOption() {
    sId = "";
    sName = "";
    sGuid = "";
    sIp = "";
    port = 1883;
    needBreakCache = 0;
    dMaxCache = 0;
    needTimingPush = 0;
    iPushInterval = 0;
    isStandard = true;
    keepAlive = 60;
  }

  std::string ToString() const {
    std::string temp = "\nId:" + sId + "\nName:" + sName + "\nGuid:" + sGuid;
    temp += "\nIp:" + sIp + "\nPort:" + std::to_string(port);
    temp += "\nNeedBreakCache:" + std::to_string(needBreakCache);
    temp += "\nMaxCache:" + std::to_string(dMaxCache);
    temp += "\nNeedTimingPush:" + std::to_string(needTimingPush);
    temp += "\nPushInterval:" + std::to_string(iPushInterval);
    temp += "\nIsStandard:";
    temp += (isStandard ? "true" : "false");
    temp += "\nKeepAlive:" + std::to_string(keepAlive);
    return temp;
  }
};

}  // namespace xboard
}  // namespace xbrother

