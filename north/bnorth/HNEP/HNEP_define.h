#pragma once

#include "HNEP_enum.h"

namespace xbrother {
namespace xboard {

//一般定义
class HNEPDefine {
 public:
  //公共

  constexpr static const char *TIME_FORMAT = "%Y-%m-%d %H:%M:%S";
  constexpr static const char *INIT_MAP = "initMap";
  constexpr static const char *DEFAULT_FILE_NAME = "请先上传文件";

  //注册配置

  constexpr static const char *REGISTER_NAME = "registerName";
  constexpr static const char *REGISTER_PASSWORD = "registerPassword";

  // SC采集机配置

  constexpr static const char *SC_IP = "SC_IP";
  constexpr static const char *SC_PORT = "SC_port";
  constexpr static const char *SC_ADDRESS = "SC_address";

  constexpr static const char *SC_WSDL = "SC_wsdl";
  constexpr static const char *SC_INPUT_TEMPLATE = "SC_inputTemplate";
  constexpr static const char *SC_OUTPUT_TEMPLATE = "SC_outputTemplate";

  // FSU信息配置

  constexpr static const char *FSU_ID = "FSU_ID";
  constexpr static const char *FSU_VERSION = "FSU_version";
  constexpr static const char *FSU_IP = "FSU_IP";
  constexpr static const char *FSU_PORT = "FSU_port";
  constexpr static const char *FSU_ADDRESS = "FSU_address";

  constexpr static const char *FSU_WSDL = "FSU_wsdl";
  constexpr static const char *FSU_INPUT_TEMPLATE = "FSU_inputTemplate";
  constexpr static const char *FSU_OUTPUT_TEMPLATE = "FSU_outputTemplate";

  constexpr static const char *FSU_MAC = "FSU_MAC";
  constexpr static const char *SITE_ID = "SiteID";
  constexpr static const char *ROOM_ID = "RoomID";
  constexpr static const char *SITE_NAME = "SiteName";
  constexpr static const char *ROOM_NAME = "RoomName";

  // ftp
  constexpr static const char *FTP_PORT = "FTP_port";
  constexpr static const char *FTP_USER = "FTP_user";
  constexpr static const char *FTP_PASSWORD = "FTP_password";
};

//只需要定义SU上报SC的报文即可

class HNEPPkType {
 public:
  constexpr static const char *LOGIN = "LOGIN";
  constexpr static const char *SEND_ALARM = "SEND_ALARM";
  constexpr static const char *SEND_DEV_CONF_DATA = "SEND_DEV_CONF_DATA";
};

// 资源表属性(表头)，30个属性对应30列
class AttributeLabel {
 public:
  constexpr static const char *THIRD_DID = "thirdDid";  //即DeviceID
  constexpr static const char *DeviceName = "DeviceName";
  constexpr static const char *DeviceType = "DeviceType";
  constexpr static const char *DeviceSubType = "DeviceSubType";
  constexpr static const char *Model = "Model";
  constexpr static const char *Brand = "Brand";
  constexpr static const char *RatedCapacity = "RatedCapacity";
  constexpr static const char *Version = "Version";
  constexpr static const char *BeginRunTime = "BeginRunTime";
  constexpr static const char *DevDescribe = "DevDescribe";
  constexpr static const char *ConfRemark = "ConfRemark";

  constexpr static const char *SPID = "SPID";  //无该字段，使用SignalID空格SignalNumber
  constexpr static const char *SignalID = "SignalID";
  constexpr static const char *SignalNumber = "SignalNumber";
  constexpr static const char *SignalName = "SignalName";
  constexpr static const char *SPType = "SPType";
  constexpr static const char *SPTypeName = "SPTypeName";
  constexpr static const char *NMAlarmID = "NMAlarmID";
  constexpr static const char *ResourceID = "ResourceID";
  constexpr static const char *MapperValue = "MapperValue";

  constexpr static const char *Operator = "Operator";
  constexpr static const char *OptionID = "OptionID";
  constexpr static const char *AlarmLevel = "AlarmLevel";
  constexpr static const char *AlarmThreshold = "AlarmThreshold";
  constexpr static const char *StartDelay = "StartDelay";
  constexpr static const char *EndDelay = "EndDelay";
  constexpr static const char *Period = "Period";
  constexpr static const char *AbsoluteVal = "AbsoluteVal";
  constexpr static const char *RelativeVal = "RelativeVal";
  constexpr static const char *Hysteresis = "Hysteresis";
  constexpr static const char *StorageRefTime = "StorageRefTime";
};

//设备属性
struct DeviceAttr {
  std::string DeviceName;     //设备名称
  std::string DeviceType;     //设备类型（按动环标准化定义）
  std::string DeviceSubType;  //设备子类型（按动环标准化定义）
  std::string Model;          //设备型号
  std::string Brand;          //设备品牌
  float RatedCapacity;        //额定容量
  std::string Version;        //版本
  std::string BeginRunTime;   //启用时间
  std::string DevDescribe;    //设备描述信息（包含设备的安装位置）
  std::string ConfRemark;     //配置预留字段
};

//测点属性
struct SpotAttr {
  std::string SignalID;        //监控点ID
  short SignalNumber;          //同设备同类监控点顺序号
  std::string SignalName;      //信号名称
  EnumType SPType;             // SignalType，枚举
  std::string SPTypeName;      // SignalType信号类型中文
  std::string NMAlarmID;       //网管告警编号
  std::string MapperValue;     //状态码
  std::string Operator;        //运算符
  int OptionID;                // OptionID
  EnumLevel AlarmLevel;        //告警级别
  std::string AlarmThreshold;  //告警门限
  int StartDelay;              //告警开始延时(单位:秒)
  int EndDelay;                //告警结束延时(单位:秒)
  int Period;                  //存储周期(单位:分钟)
  std::string AbsoluteVal;     //变化绝对阀值
  std::string RelativeVal;     //百分比阀值(单位:%)
  std::string Hysteresis;      //告警回差
  std::string StorageRefTime;  //存储参考时间
};

}  // namespace xboard
}  // namespace xbrother