#ifndef NORTH_DEFINE_H
#define NORTH_DEFINE_H

#include <string>

enum E_SystemType {
  Unknown = 0,
  V6 = 1,
  AUorGUorKE = 2,
  V7 = 3,
  AUO = 4,
  AUv2 = 5,
  CommonThirdParty = 10
};

enum ENorthStatus {
  NorthStatus_Unknown,
  NorthStatus_Serving,
  NorthStatus_NotServing,
  NorthStatus_ServiceUnknown
};

enum class ResourcePullMode {
  FullRefresh = 0,
  ReconnectCheck = 1,
};

/*---------------------------struction----------------------------*/
struct TNorthOption {
  std::string sId;        // Xnorth内部标识唯一ID
  std::string sName;      //实例名称
  std::string sGuid;      // 用于KE系统标识唯一ID
  std::string sPassword;  //密码

  std::string sIp;  //北向IP
  int port;         //北向端口

  int needBreakCache;
  double dMaxCache;
  int needTimingPush;
  int iPushInterval;
  bool isStandard;
  int keepAlive;
  std::string resourceSyncMode;
  std::string resourceSyncStatePath;
  // 阶段一止血相关配置（默认值等价于改动前行为）
  bool persistPushState;            // 持久化"已全量推送"标记，重启后避免重复全量
  int historyReplayDelayMaxMs;      // 历史回放启动随机抖动上限(ms)，0=立即
  int historyReplayMinIntervalMs;   // 历史回放逐条最小间隔(ms)，0=沿用原逻辑
  bool cacheEventOnBreak;           // 断线时是否缓存事件，与测点值缓存对齐

  TNorthOption() {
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
    resourceSyncMode = "full";
    resourceSyncStatePath = "";
    persistPushState = false;
    historyReplayDelayMaxMs = 0;
    historyReplayMinIntervalMs = 0;
    cacheEventOnBreak = false;
  }

  std::string ToString() {
    std::string temp = "\nId :" + sId + "\nName :" + sName + "\nGuid :" + sGuid;
    temp += "\nIp :" + sIp + "\nPort :" + std::to_string(port) + "\nNeedBreakCache :" + std::to_string(needBreakCache);
    temp += "\nMaxCache :" + std::to_string(dMaxCache) + "\nneedTimingPush :" + std::to_string(needTimingPush);
    temp += "\nPushInterval :" + std::to_string(iPushInterval);
    if (isStandard) {
      temp += "\nisStandard :true";
    } else {
      temp += "\nisStandard :false";
    }
    temp += "\nkeepAlive :" + std::to_string(keepAlive);
    temp += "\nresourceSyncMode :" + resourceSyncMode;
    temp += "\npersistPushState :" + std::to_string(persistPushState);
    temp += "\nhistoryReplayDelayMaxMs :" + std::to_string(historyReplayDelayMaxMs);
    temp += "\nhistoryReplayMinIntervalMs :" + std::to_string(historyReplayMinIntervalMs);
    temp += "\ncacheEventOnBreak :" + std::to_string(cacheEventOnBreak);

    return temp;
  }
};

struct TResource {
  std::string sResourceId;
  std::string sParentId;
  ulong lVersion;
  uint iDeleted;
  std::string sAttr;
};

struct TValue {
  std::string sResourceId;
  std::string sValue;
  uint iStatus;
  ulong lTimestamp;
};

struct TEvent {
  std::string sResourceId;
  int iType;
  int iLevel;
  int iSystemType;
};

//需要持久化的状态
struct TPersistentStatus {
  std::string sId;     // Xnorth内部标识唯一ID
  bool bListResource;  //是否已推送资源列表
};
#endif