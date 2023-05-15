#pragma once

namespace xbrother {
namespace ctc {

//一般定义
class CTCDefine {
 public:
  constexpr static const char *TIME_FORMAT = "%Y-%m-%d %H:%M:%S";
};

//电信运营商独有的属性名称
class AttributeLabel {
 public:
  constexpr static const char *DEVICE_NAME = "deviceName";
  constexpr static const char *DEVICE_HL_TYPE = "deviceHLType";
  constexpr static const char *DEVICE_TYPE = "deviceType";
  constexpr static const char *SP_NAME = "SPName";
  constexpr static const char *SP_NICE_NAME = "SpNiceName";
  constexpr static const char *SP_TYPE = "SPType";
  constexpr static const char *UNIT = "unit";
  constexpr static const char *SIGNAL_TYPE = "signalType";
  constexpr static const char *ALARM_MEANING = "alarmMeaning";
  constexpr static const char *NORMAL_MEANING = "normalMeaning";
  constexpr static const char *MAPPER_VALUE = "mapperValue";  //状态码、映射到本地测点应该赋予的值
};

}  // namespace ctc
}  // namespace xbrother