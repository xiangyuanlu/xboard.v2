
//不需要存储Resource，只需在导入导出时使用
#pragma once
#include <string>
#include <vector>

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
  std::string deviceName;  //设备名
  std::string deviceID;    //设备编码
  std::string spotName;    //测点名称
  std::string OID;         //信号点OID，全局唯一
  std::string valueType;   //值类型
  std::string spotID;      //测点标准化ID，对设备唯一
  std::string access;      //读写权限
  std::string _unit;       //单位
  std::string valueEnum;   //值列举
  std::string deviceType;  //设备类型
};

struct MIbArguments {
  MIbArguments() {
    defaultValue = "-99999";
    disconnectValue = "-99998";
    unsupportOidValue = "-99997";
    unknownErrorValue = "-9999";
  }
  std::string defaultValue;       //初始值
  std::string disconnectValue;    //丢失连接的值
  std::string unsupportOidValue;  //未定义的oid值
  std::string unknownErrorValue;  //有定义但没获取到的值
};
