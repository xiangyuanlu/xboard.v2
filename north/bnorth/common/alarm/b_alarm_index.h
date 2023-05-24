#pragma once

struct ResourceData {
  std::string deviceID;
  std::string SPID;
  std::string SPType;
  std::string SPName;
  std::string SpNiceName;
  std::string resourceID;
  std::string operators;
  std::string optionID;
  std::string alarmLevel;
  std::string alarmThreshold;
  std::string startDelay;
  std::string endDelay;
  std::string period;
  std::string absoluteVal;
  std::string relativeVal;
  std::string hysteresis;
};

class AlarmAttributeLabel {
 public:
  constexpr static const char *THIRDD_ID = "thirdDid";
  constexpr static const char *SPID = "SPID";
  constexpr static const char *SPNAME = "SPName";
  constexpr static const char *SPType = "SPType";
  constexpr static const char *SPNICENAME = "SpNiceName";
  constexpr static const char *RESOURCE_ID = "resourceID";
  constexpr static const char *OPERATOR = "operator";
  constexpr static const char *OPTION_ID = "optionID";
  constexpr static const char *ALARM_LEVEL = "alarmLevel";
  constexpr static const char *ALARM_THRESHOLD = "alarmThreshold";
  constexpr static const char *START_DELAY = "startDelay";
  constexpr static const char *END_DELAY = "endDelay";
  constexpr static const char *PERIOD = "period";
  constexpr static const char *ABSOLUTEVAL = "absoluteVal";
  constexpr static const char *RELATIVEVAL = "relativeVal";
  constexpr static const char *HYSTERESIS = "hysteresis";
};