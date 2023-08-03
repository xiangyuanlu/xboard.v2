// TODO:弃用

#pragma once

namespace xbrother {
namespace xboard {

class RuleAttributeLabel {
 public:
  constexpr static const char *THIRDD_ID = "ThirdDid";
  constexpr static const char *DEVICENAME = "DeviceName";
  constexpr static const char *SPID = "SPID";
  constexpr static const char *SPNAME = "SPName";
  constexpr static const char *SPType = "SPType";
  constexpr static const char *SPNICENAME = "SpNiceName";
  constexpr static const char *RESOURCE_ID = "ResourceID";
  constexpr static const char *OPERATOR = "Operator";
  constexpr static const char *OPTION_ID = "OptionID";
  constexpr static const char *ALARM_LEVEL = "AlarmLevel";
  constexpr static const char *ALARM_THRESHOLD = "AlarmThreshold";
  constexpr static const char *START_DELAY = "StartDelay";
  constexpr static const char *END_DELAY = "EndDelay";
  constexpr static const char *PERIOD = "Period";
  constexpr static const char *ABSOLUTEVAL = "AbsoluteVal";
  constexpr static const char *RELATIVEVAL = "RelativeVal";
  constexpr static const char *HYSTERESIS = "Hysteresis";
};

}  // namespace xboard
}  // namespace xbrother