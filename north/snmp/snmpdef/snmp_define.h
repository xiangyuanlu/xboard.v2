
#pragma once
#include <map>
#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"
#include "snmp_pp/snmp_pp.h"

namespace xbrother {
namespace xboard {
// SNMP动作flag
#define SNMP_EXPORT "1"
#define SNMP_EXPORT_DIY "-1"
#define SNMP_START "start"
#define SNMP_UPDATE_ALL "update"
//进度从0开始，current=total时表示已经成功
//更新默认资源分三步：更新资源、解析资源、应用资源
#define SNMP_UPDATE_DEFAULT_STEP 3
//更新自定义资源分四步：更新资源、加载资源表、解析资源、应用资源
#define SNMP_UPDATE_DIY_STEP 4
//导出默认资源表分大约四步：更新资源、解析设备测点资源、解析静态资源、保存资源
#define SNMP_EXPORT_DEFAULT_STEP 4

//读写权限
enum ValueAccess : char { VRead = 'r', VWrite = 'w', VReadWrite = 'x' };
//进度信息状态
enum MsgStatus {
  Loading = 1,  //加载
  Finished,     //完成
  Waiting,      //等待
  Disabled      //失效
};

//数对的哈希函数,用于绑定设备编码和测点ID作为测点的一个唯一标识
struct hash_pair {
  template <class T1, class T2>
  size_t operator()(const std::pair<T1, T2>& p) const {
    auto hash1 = std::hash<T1>{}(p.first);
    auto hash2 = std::hash<T2>{}(p.second);
    return hash1 ^ hash2;
  }
};

// (did+sid)-oid
typedef std::unordered_map<std::pair<std::string, std::string>, std::string,
                           hash_pair>
    DelegateRID2OIDMap;

// 只适用于规整OID：根ID（1.3.6.1.4.1.59326）+设备七层结构编号+SID+设备编号
//确保传入的ID分割符为.
class OidNode {
 public:
  //从四段规则构建,对设备暂时使用SID="0"
  OidNode(std::string deviceType, std::string SID, int index);
  //从OID和SID构建
  OidNode(std::string OID, std::string SID);
  //从四段规则生成
  static std::string GetOIDFromDefault(std::string deviceType, std::string SID,
                                       int index);
  //从类似的OID和自身SID生成,对设备暂时使用SID="0"
  static std::string GetOIDFromExist(std::string OID, std::string SID);
  static int GetIndexFromExist(const std::string& OID);
  // 转换id格式
  static std::string ConvertIDStyle(std::string str, const char formatChar);

  inline std::string GetOID() { return OID; }
  inline std::string GetRootID() { return rootID; }
  inline std::string GetDeviceType() { return deviceType; }
  inline std::string GetSID() { return SID; }
  inline int GetIndex() { return index; }

 private:
  std::string OID;
  std::string rootID;
  std::string deviceType;
  std::string SID;
  int index;
};

//基于SpotValue
struct MibValue {
  MibValue();
  MibValue(std::string _value);
  MibValue(std::string _resourceID, std::string _access,
           std::variant<int, std::string> _value = "-99999",
           bool _integer = false,
           XbrotherStatus _status = XbrotherStatus::Normal);
  std::string resourceID;  //资源ID
  std::variant<int, std::string> value;
  bool isInteger;
  XbrotherStatus status;    //值状态，关系到系统
  ValueAccess valueAccess;  //读写权限
};

//信号点名称、信号点OID、值类型、测点ID、固定点值、读写权限、描述
struct StaticMibValue {
  StaticMibValue() {
    value = "AU02-SNMP北向";
    description = "系统名称";
  }
  std::string OID;
  std::string value;
  std::string description;
};

#define SNMP_SYSTEM_NAME "systemName"

//线程安全的静态资源map注意有序
class StaticValueMap {
 public:
  void SetValue(std::map<std::string, StaticMibValue>&& valueMap);
  void SetValue(const std::string& sKey, const std::string& sValue);
  void SetValue(const std::string& sKey, const StaticMibValue& sValue);

  const std::map<std::string, StaticMibValue>& Content();
  void Clear();

 private:
  //信号点名称-(OID、值、描述)
  std::map<std::string, StaticMibValue> m_valueMap;
  std::mutex m_mtx;
};

//服务配置
struct SnmpOption {
  SnmpOption() {
    port = -1;
    version = Snmp_pp::version2c;
    readCommunityKey = "public";
    writeCommunityKey = "private";
  }
  SnmpOption(int p, Snmp_pp::snmp_version _version, const char* r,
             const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
    version = _version;
  }
  SnmpOption(int p, char _version, const char* r, const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
    switch (_version) {
      case '1':
        version = Snmp_pp::version1;
        break;
      // case '3':
      //   version = Snmp_pp::version3;
      //   break;
      default:
        version = Snmp_pp::version2c;
        break;
    }
  }
  int port;                       //监听端口号
  Snmp_pp::snmp_version version;  // snmp版本
  Snmp_pp::OctetStr readCommunityKey;
  Snmp_pp::OctetStr writeCommunityKey;
};
}  // namespace xboard
}  // namespace xbrother