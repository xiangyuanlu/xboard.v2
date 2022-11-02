#include "mib_define.h"

/*** OidNode ***/

OidNode::OidNode(std::string _deviceType, std::string _SID, int _index)
    : deviceType(_deviceType), SID(_SID), index(_index) {
  rootID = "1.3.6.1.4.1.59326";
  OID = SID.empty()
            ? rootID + '.' + _deviceType + ".0." + std::to_string(_index)
            : rootID + '.' + _deviceType + '.' + _SID + '.' +
                  std::to_string(_index);
}

OidNode::OidNode(std::string _OID, std::string _SID) {
  OID = _OID;
  SID = _SID.empty() ? "0" : SID;
  std::size_t i, rootPos, devicePos, SIDPos;
  for (i = rootPos = 0; i < 7; ++i) {
    rootPos = OID.find_first_of('.', rootPos + 1);
  }
  rootID = OID.substr(0, rootPos);
  for (devicePos = rootPos + 1; i < 14; ++i) {
    devicePos = OID.find_first_of('.', devicePos + 1);
  }
  deviceType = OID.substr(rootPos + 1, devicePos - rootPos - 1);
  SIDPos = OID.find_last_of('.');
  index = std::stoi(OID.substr(SIDPos + 1));
}

std::string OidNode::getOIDFromDefault(std::string deviceType, std::string SID,
                                       int index) {
  return "1.3.6.1.4.1.59326." + deviceType + '.' + ConvertIDStyle(SID, '.') +
         '.' + std::to_string(index);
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

int OidNode::getIndexFromExist(const std::string& OID) {
  std::size_t SIDPos = OID.find_last_of('.');
  auto indexStr = OID.substr(SIDPos + 1);
  return std::stoi(indexStr);
}

/**
 * @brief 切换id分割符的格式
 *
 * @param str id
 * @param formatChar 需要使用的分割符字符: _ 或 .
 * @return ** void
 */
std::string OidNode::ConvertIDStyle(std::string str, const char formatChar) {
  switch (formatChar) {
    case '.':
      for (auto& s : str) {
        if (s == '_') s = formatChar;
      }
      break;
    case '_':
      for (auto& s : str) {
        if (s == '.') s = formatChar;
      }
      break;
    default:
      break;
  }
  return str;
}

IDResource::IDResource() {
  deviceID = "";
  OID = "";
  spotID = "";
};

IDResource::IDResource(std::string deviceID, std::string OID,
                       std::string spotID)
    : deviceID(deviceID), OID(OID), spotID(spotID){};

bool IDResource::Equal(const IDResource& other) {
  return (deviceID == other.deviceID && spotID == other.spotID);
}

MibResource::MibResource() {
  OID = "";                     //信号点OID
  deviceName = "";              //设备名
  spotName = "";                //测点名称
  valueType = "DisplayString";  //值类型
  access = "r";                 //读写权限
  _unit = "";                   //单位
  valueEnum = "";               //值列举
  deviceType = "";              //设备类型
  transferParams = "";          //通信参数
  resourceID = "";              //资源ID
  isDevice = false;             //是设备
  deviceIndex = 1;              //设备序号
}

MibResource::MibResource(std::pair<std::string, std::string> _ridDelegate) {
  ridDelegate = _ridDelegate;
  OID = "";                     //信号点OID
  deviceName = "";              //设备名
  spotName = "";                //测点名称
  valueType = "DisplayString";  //值类型
  access = "r";                 //读写权限
  _unit = "";                   //单位
  valueEnum = "";               //值列举
  deviceType = "";              //设备类型
  transferParams = "";          //通信参数
  resourceID = "";              //资源ID
  isDevice = false;             //是设备
  deviceIndex = 1;              //设备序号
}

std::vector<std::string> MibResource::toVector() {
  std::vector<std::string> res = {
      deviceName, ridDelegate.first,  spotName,      OID,
      valueType,  ridDelegate.second, access,        _unit,
      valueEnum,  deviceType,         transferParams};
  return res;
}

MibValue::MibValue() {
  resourceID = "-1";
  status = XbrotherStatus::CommunicationError;
  valueAccess = ValueAccess::VRead;
  isInteger = false;
}

//静态资源的值
MibValue::MibValue(std::string _value) {
  resourceID = "-1";
  value = _value;
  status = XbrotherStatus::Normal;
  valueAccess = ValueAccess::VRead;
  isInteger = false;
}

//对于设备，value保持为设备名status保持为normal
//对于测点，只写测点value保持为unknownErrorValue
//错误的值类型，一律视为DisplayString
MibValue::MibValue(std::string _resourceID, std::string _access, int _value,
                   bool _integer, XbrotherStatus _status)
    : resourceID(_resourceID),
      value(_value),
      isInteger(_integer),
      status(_status) {
  //_access直接来源于cmdb
  if (_access == "r") {
    valueAccess = ValueAccess::VRead;
  } else if (_access == "w") {
    valueAccess = ValueAccess::VWrite;
  } else {
    valueAccess = ValueAccess::VReadWrite;
  }
}