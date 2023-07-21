#pragma once

namespace xbrother {
namespace hnep {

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

//电信运营商独有的属性名称
class AttributeLabel {
 public:
  constexpr static const char *DEVICE_ID = "DeviceID";
  constexpr static const char *DEVICE_NAME = "DeviceName";
  constexpr static const char *DEVICE_HL_TYPE = "DeviceHLType";
  constexpr static const char *DEVICE_TYPE = "DeviceType";
  constexpr static const char *SP_NAME = "SPName";
  constexpr static const char *SP_NICE_NAME = "SpNiceName";
  constexpr static const char *SP_TYPE = "SPType";
  constexpr static const char *UNIT = "Unit";
  constexpr static const char *SIGNAL_TYPE = "SignalType";
  constexpr static const char *ALARM_MEANING = "AlarmMeaning";
  constexpr static const char *NORMAL_MEANING = "NormalMeaning";
  constexpr static const char *MAPPER_VALUE = "MapperValue";  //状态码、映射到本地测点应该赋予的值
};

}  // namespace hnep
}  // namespace xbrother