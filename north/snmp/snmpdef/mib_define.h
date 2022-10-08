
//不需要存储Resource，只需在导入导出时使用
#pragma once

#include "pkg/boarddef/spot_value.h"
// snmp值类型
// #define DisplayStringStr "DisplayString"
// #define IntegerStr "Integer"
enum SnmpValueType : unsigned char { DisplayString = 1, Integer };
//读写权限
enum ValueAccess : char { VRead = 'r', VWrite = 'w', VReadWrite };

// 只适用于规整OID：根ID（1.3.6.1.4.1.59326）+设备七层结构编号+SID+设备编号
class OidNode {
 public:
  //从四段规则构建
  OidNode(std::string deviceType, int index, std::string SID = "0");
  //从OID和SID构建
  OidNode(std::string OID, std::string SID);
  //从类似的OID和自身SID生成
  static std::string getOIDFromExist(std::string OID, std::string SID);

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

class MibResource {
 public:
  MibResource();
  std::vector<std::string> toVector();
  std::string deviceName;      //设备名
  std::string deviceID;        //设备编码
  std::string spotName;        //测点名称
  std::string OID;             //信号点OID，全局唯一
  std::string valueType;       //值类型
  std::string spotID;          //测点标准化ID，对设备唯一
  std::string access;          //读写权限
  std::string _unit;           //单位
  std::string valueEnum;       //值列举
  std::string deviceType;      //设备类型
  std::string transferParams;  //通信参数
};

//基于SpotValue
struct MibValue {
  MibValue() {
    value = "";
    status = XbrotherStatus::CommunicationError;
    valueType = SnmpValueType::DisplayString;
    valueAccess = ValueAccess::VRead;
  }
  //对于设备，value保持为设备名status保持为normal
  //对于测点，只写测点value保持为unknownErrorValue
  MibValue(std::string _type, std::string _access, std::string _value = "",
           XbrotherStatus _status = XbrotherStatus::CommunicationError)
      : value(_value), status(_status) {
    valueType =
        _type[0] == 'i' ? SnmpValueType::Integer : SnmpValueType::DisplayString;
    if (_access == "r") {
      valueAccess = ValueAccess::VRead;
    } else if (_access == "w") {
      valueAccess = ValueAccess::VWrite;
    } else {
      valueAccess = ValueAccess::VReadWrite;
    }
  }
  std::string value;
  XbrotherStatus status;    //值状态，关系到系统
  SnmpValueType valueType;  // DisplayString, Integer
  ValueAccess valueAccess;  //读写权限
};

struct MIbArguments {
  MIbArguments() {
    unknownRid = "-1";
    defaultValue = "-99999";
    disconnectValue = "-99998";
    unknownOidValue = "-99997";
    unknownErrorValue = "-9999";
  }
  // rid:
  const char* unknownRid;  //没有rid与之对应
  // value:
  const char* defaultValue;       //初始值
  const char* disconnectValue;    //丢失连接的值
  const char* unknownOidValue;    //未定义的oid值
  const char* unknownErrorValue;  //有定义但没获取到的值
};
