#pragma once

#include "CTCC_enum.h"

namespace xbrother {
namespace xboard {

//一般定义
class CTCCDefine {
 public:
  //公共

  constexpr static const char *TIME_FORMAT = "%Y-%m-%d %H:%M:%S";
  constexpr static const char *INIT_MAP = "initMap";
  constexpr static const char *DEFAULT_FILE_NAME = "请先上传文件";

  //注册配置

  constexpr static const char *REGISTER_IP = "registerIP";
  constexpr static const char *REGISTER_PORT = "registerPort";
  constexpr static const char *REGISTER_NAME = "registerName";
  constexpr static const char *REGISTER_PASSWORD = "registerPassword";

  // SC采集机配置

  constexpr static const char *SC_IP = "SC_IP";
  constexpr static const char *SC_PORT = "SC_port";
  constexpr static const char *SC_ADDRESS = "SC_address";

  constexpr static const char *SC_WSDL = "SC_wsdl";
  constexpr static const char *SC_INPUT_TEMPLATE = "SC_inputTemplate";
  constexpr static const char *SC_OUTPUT_TEMPLATE = "SC_outputTemplate";

  // SU信息配置

  constexpr static const char *SU_ID = "SU_ID";
  constexpr static const char *SU_IP = "SU_IP";
  constexpr static const char *SU_PORT = "SU_port";
  constexpr static const char *SU_ADDRESS = "SU_address";
  constexpr static const char *WHITE_LIST = "whiteList";

  constexpr static const char *SU_WSDL = "SU_wsdl";
  constexpr static const char *SU_INPUT_TEMPLATE = "SU_inputTemplate";
  constexpr static const char *SU_OUTPUT_TEMPLATE = "SU_outputTemplate";

  constexpr static const char *MANUFACTURER = "manufacturer";
  constexpr static const char *HARDWARE_MODEL = "hardwareModel";
  constexpr static const char *HARDWARE_VERSION = "hardwareVersion";
  constexpr static const char *SOFTWARE_VERSION = "softwareVersion";

  // ftp
  constexpr static const char *FTP_PORT = "FTP_port";
  constexpr static const char *FTP_USER = "FTP_user";
  constexpr static const char *FTP_PASSWORD = "FTP_password";
};

//只需要定义SU上报SC的报文即可

class CTCCPkType {
 public:
  constexpr static const char *LOGIN = "LOGIN";
  constexpr static const char *LOGIN_CODE = "101";
  constexpr static const char *SUREADY = "SUREADY";
  constexpr static const char *SUREADY_CODE = "103";
  constexpr static const char *ASK_SCHEMECONFIG = "ASK_SCHEMECONFIG";
  constexpr static const char *ASK_SCHEMECONFIG_CODE = "201";
  constexpr static const char *ASK_FACTORYCONFIG = "ASK_FACTORYCONFIG";
  constexpr static const char *ASK_FACTORYCONFIG_CODE = "301";
  constexpr static const char *SEND_FACTORYCONFIG = "SEND_FACTORYCONFIG";
  constexpr static const char *SEND_FACTORYCONFIG_CODE = "303";
  constexpr static const char *SEND_ALARM = "SEND_ALARM";
  constexpr static const char *SEND_ALARM_CODE = "601";
  constexpr static const char *SEND_SMARTDOOR = "SEND_SMARTDOOR";
  constexpr static const char *SEND_SMARTDOOR_CODE = "1205";
  constexpr static const char *SEND_DOOREVENT = "SEND_DOOREVENT";
  constexpr static const char *SEND_DOOREVENT_CODE = "1207";
  constexpr static const char *SEND_SMARTDOORUSER = "SEND_SMARTDOORUSER";
  constexpr static const char *SEND_SMARTDOORUSER_CODE = "1211";

  constexpr static const char *SEND_DATA = "SEND_DATA";
  constexpr static const char *SEND_DATA_CODE = "505";
};

// 资源表属性(表头)，24个属性对应24列，如果需要定义，直接使用值作为变量名
// class AttributeLabel {
//  public:
//   constexpr static const char *THIRD_DID = "thirdDid";
//   constexpr static const char *DEVICE_NAME = "DeviceName";
//   constexpr static const char *DEVICE_HL_TYPE = "DeviceHLType";
//   constexpr static const char *DEVICE_TYPE = "DeviceType";

//   constexpr static const char *SPID = "SPID";
//   constexpr static const char *SP_NAME = "SPName";
//   constexpr static const char *SP_NICE_NAME = "SpNiceName";
//   constexpr static const char *SP_TYPE = "SPType";
//   constexpr static const char *UNIT = "Unit";
//   constexpr static const char *SIGNAL_TYPE = "SignalType";
//   constexpr static const char *ALARM_MEANINGS = "AlarmMeanings";
//   constexpr static const char *NORMAL_MEANINGS = "NormalMeanings";
//   constexpr static const char *RESOURCE_ID = "resourceID";
//   constexpr static const char *MAPPER_VALUE = "MapperValue";

//   constexpr static const char *OPERATOR = "operator";
//   constexpr static const char *OPTION_ID = "OptionID";
//   constexpr static const char *ALARM_LEVEL = "alarmLevel";
//   constexpr static const char *ALARM_THRESHOLD = "alarmThreshold";
//   constexpr static const char *START_DELAY = "startDelay";
//   constexpr static const char *END_DELAY = "endDelay";
//   constexpr static const char *PERIOD = "period";
//   constexpr static const char *ABSOLUTE_VAL = "absoluteVal";
//   constexpr static const char *RELATIVE_VAL = "relativeVal";
//   constexpr static const char *HYSTERESIS = "hysteresis";
// };

/*
属性定义，根据需要选择合适的类型
经常使用的属性，用实际使用的类型
存储用的属性，用string
 */

//设备属性
struct DeviceAttr {
  std::string DeviceName;
  std::string DeviceType;  //设备类型
  int DeviceHLType;
};

//测点属性
struct SpotAttr {
  std::string SPName;          // SPName
  std::string SpNiceName;      // SpNiceName
  EnumType SPType;             // SPType
  std::string Unit;            //单位
  std::string SignalType;      //信号类型
  std::string AlarmMeanings;   // AlarmMeanings
  std::string NormalMeanings;  // NormalMeanings
  std::string MapperValue;     //状态码
  std::string Operator;        //运算符
  EnumConfigOption OptionID;   // OptionID
  EnumAlarmLevel AlarmLevel;   //告警级别
  std::string AlarmThreshold;  //告警门限
  int StartDelay;              //告警开始延时(单位:秒)
  int EndDelay;                //告警结束延时(单位:秒)
  int Period;                  //存储周期(单位:分钟)
  std::string AbsoluteVal;     //变化绝对阀值
  std::string RelativeVal;     //百分比阀值(单位:%)
  std::string Hysteresis;      //告警回差(未使用到)
  std::string SOName;          //设备名称
  std::string SO_Manufac;      //设备制造商
  std::string SO_Model;        //设备型号
  std::string SO_OutputCapacity;  //设备容量
  std::string SO_OutputUnit;      //设备容量单位
  std::string SO_StartTime;       //设备投产时间
};

}  // namespace xboard
}  // namespace xbrother