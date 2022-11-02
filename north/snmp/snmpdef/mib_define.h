
//不需要存储Resource，只需在导入导出时使用
#pragma once
#include <variant>

#include "pkg/boarddef/spot_value.h"
//读写权限
enum ValueAccess : char { VRead = 'r', VWrite = 'w', VReadWrite = 'x' };

//数对的哈希函数,用于绑定设备编码和测点ID作为测点的一个唯一标识
struct hash_pair {
  template <class T1, class T2>
  size_t operator()(const std::pair<T1, T2>& p) const {
    auto hash1 = std::hash<T1>{}(p.first);
    auto hash2 = std::hash<T2>{}(p.second);
    return hash1 ^ hash2;
  }
};

// 只适用于规整OID：根ID（1.3.6.1.4.1.59326）+设备七层结构编号+SID+设备编号
//确保传入的ID分割符为.
class OidNode {
 public:
  //从四段规则构建,对设备暂时使用SID="0"
  OidNode(std::string deviceType, std::string SID, int index);
  //从OID和SID构建
  OidNode(std::string OID, std::string SID);
  //从四段规则生成
  static std::string getOIDFromDefault(std::string deviceType, std::string SID,
                                       int index);
  //从类似的OID和自身SID生成,对设备暂时使用SID="0"
  static std::string getOIDFromExist(std::string OID, std::string SID);
  static int getIndexFromExist(const std::string& OID);
  // 转换id格式
  static std::string ConvertIDStyle(std::string str, const char formatChar);

  inline std::string getOID() { return OID; }
  inline std::string getRootID() { return rootID; }
  inline std::string getDeviceType() { return deviceType; }
  inline std::string getSID() { return SID; }
  inline int getIndex() { return index; }

 private:
  std::string OID;
  std::string rootID;
  std::string deviceType;
  std::string SID;
  int index;
};

class IDResource {
 public:
  IDResource();
  IDResource(std::string deviceID, std::string OID, std::string spotID);
  //设备编码和测点id相同
  bool Equal(const IDResource& other);
  std::string deviceID;  //设备编码
  std::string OID;       //信号点OID，全局唯一
  std::string spotID;    //测点标准化ID，对设备唯一
};

class MibResource {
 public:
  MibResource();
  MibResource(std::pair<std::string, std::string> ridDelegate);
  std::vector<std::string> toVector();

  std::pair<std::string, std::string> ridDelegate;  //设备编码+测点ID
  std::string OID;                                  //信号点OID
  std::string deviceName;                           //设备名
  std::string spotName;                             //测点名称
  std::string valueType;                            //值类型
  std::string access;                               //读写权限
  std::string _unit;                                //单位
  std::string valueEnum;                            //值列举
  std::string deviceType;                           //设备类型
  std::string transferParams;                       //通信参数
  //****以下不保存在点表中
  std::string resourceID;  //资源ID
  bool isDevice;           //是设备
  int deviceIndex;         //设备序号
};

//基于SpotValue
struct MibValue {
  MibValue();
  MibValue(std::string _value);
  MibValue(std::string _resourceID, std::string _access, int _value = 0,
           bool _integer = false,
           XbrotherStatus _status = XbrotherStatus::CommunicationError);
  std::string resourceID;  //资源ID
  std::variant<int, std::string> value;
  bool isInteger;
  XbrotherStatus status;    //值状态，关系到系统
  ValueAccess valueAccess;  //读写权限
};
