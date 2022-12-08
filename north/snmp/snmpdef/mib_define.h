
#pragma once
#include <variant>

#include "pkg/boarddef/spot_value.h"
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

// class MibResource {
//  public:
//   MibResource();
//   MibResource(std::pair<std::string, std::string> ridDelegate);

//   std::pair<std::string, std::string> ridDelegate;  //设备编码+测点ID
//   std::string OID;                                  //信号点OID
//   std::string deviceName;                           //设备名
//   std::string spotName;                             //测点名称
//   std::string valueType;                            //值类型
//   std::string access;                               //读写权限
//   std::string _unit;                                //单位
//   std::string valueEnum;                            //值列举
//   std::string deviceType;                           //设备类型
//   std::string transferParams;                       //通信参数
//   //****以下不保存在点表中
//   std::string resourceID;  //资源ID
//   int deviceIndex;         //设备序号
// };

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
