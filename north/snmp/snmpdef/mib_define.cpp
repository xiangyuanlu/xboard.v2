#include "mib_define.h"

/*** OidNode ***/

OidNode::OidNode(std::string deviceType, int index, std::string SID)
    : deviceType(deviceType), index(index), SID(SID) {
  rootID = "1.3.6.1.4.1.59326";
  OID = rootID + '.' + deviceType + '.' + SID + '.' + std::to_string(index);
}

OidNode::OidNode(std::string OID, std::string SID) : OID(OID), SID(SID) {
  std::size_t i, rootPos, devicePos, SIDPos;
  for (i = rootPos = 0; i < 7; ++i) {
    rootPos = OID.find_first_of('.', rootPos + 1);
  }
  rootID = OID.substr(0, rootPos);
  for (devicePos = rootPos + 1; i < 14; ++i) {
    devicePos = OID.find_first_of('.', devicePos + 1);
  }
  deviceType = OID.substr(rootPos, devicePos);
  SIDPos = OID.find_last_of('.');
  index = std::stoi(OID.substr(SIDPos + 1));
}

// OID结构x.x.x.x.x.x.x-rootPos-x.x.x.x.x.x.x-devicePos-xxx-SIDPos-x
std::string OidNode::getOIDFromExist(std::string OID, std::string SID) {
  std::size_t devicePos = 0;
  for (int i = 0; i < 14; ++i) {
    devicePos = OID.find_first_of('.', devicePos + 1);
  }
  devicePos++;
  std::size_t SIDPos = OID.find_last_of('.');

  OID.erase(devicePos, SIDPos - devicePos);
  OID.insert(devicePos, SID);
  return OID;
}

MibResource::MibResource() {
  deviceName = "";              //设备名
  deviceID = "";                //设备编码
  spotName = "";                //测点名称
  OID = "";                     //信号点OID，全局唯一
  valueType = "DisplayString";  //值类型
  spotID = "";                  //测点标准化ID，对设备唯一
  access = "r";                 //读写权限
  _unit = "";                   //单位
  valueEnum = "";               //值列举
  deviceType = "";              //设备类型
  transferParams = "";
}

std::vector<std::string> MibResource::toVector() {
  std::vector<std::string> res = {deviceName, deviceID,   spotName,      OID,
                                  valueType,  spotID,     access,        _unit,
                                  valueEnum,  deviceType, transferParams};
  return res;
}