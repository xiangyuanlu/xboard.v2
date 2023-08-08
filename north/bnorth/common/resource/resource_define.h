#pragma once

namespace xbrother {
namespace xboard {
//资源名（运营商独有的不应在此定义
class ResourceLabel {
 public:
  constexpr static const char *RESOURCE_KEY = "resKey";
  constexpr static const char *DEVICE = "device";
  constexpr static const char *SPOT_STORED = "spotStored";
  constexpr static const char *SPOT_TEMP = "spotTemp";
  constexpr static const char *THIRD_DID = "thirdDid";
  constexpr static const char *SPID = "SPID";
  constexpr static const char *RESOURCE_ID = "resourceID";
};

class RuleAttributeLabel {
 public:
  constexpr static const char *THIRDD_ID = "thirdDid";
  constexpr static const char *DEVICENAME = "DeviceName";
  constexpr static const char *SPID = "SPID";
  constexpr static const char *SPNAME = "SPName";
  constexpr static const char *SPType = "SPType";
  constexpr static const char *SPNICENAME = "SpNiceName";
  constexpr static const char *RESOURCE_ID = "resourceID";
  constexpr static const char *OPERATOR = "operator";
  constexpr static const char *OPTION_ID = "OptionID";
  constexpr static const char *ALARM_LEVEL = "alarmLevel";
  constexpr static const char *ALARM_THRESHOLD = "alarmThreshold";
  constexpr static const char *START_DELAY = "startDelay";
  constexpr static const char *END_DELAY = "endDelay";
  constexpr static const char *PERIOD = "period";
  constexpr static const char *ABSOLUTEVAL = "absoluteVal";
  constexpr static const char *RELATIVEVAL = "relativeVal";
  constexpr static const char *HYSTERESIS = "hysteresis";
};

}  // namespace xboard
}  // namespace xbrother