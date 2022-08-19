#ifndef NORTH_DEFINE_H
#define NORTH_DEFINE_H

#include <string>

enum E_SystemType
{
  Unknown = 0,
  V6 = 1,
  AUorGUorKE = 2,
  V7 = 3,
  AUO = 4,
  AUv2 = 5,
  CommonThirdParty = 10
};

enum ENorthStatus
{
  NorthStatus_Unknown,
  NorthStatus_Serving,
  NorthStatus_NotServing,
  NorthStatus_ServiceUnknown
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
  }

  std::string ToString() {
    std::string temp = "sId=" + sId + " sName=" + sName + " sGuid=" + sGuid;
    temp += " sIp=" + sIp + " port=" + std::to_string(port) + " needBreakCache=" + std::to_string(needBreakCache);
    temp += " dMaxCache=" + std::to_string(dMaxCache) + " needTimingPush=" + std::to_string(needTimingPush);
    temp += " iPushInterval=" + std::to_string(iPushInterval);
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