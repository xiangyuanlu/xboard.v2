#include "CTCC_resource_indexer.h"

#include "CTCC_define.h"

namespace xbrother {
namespace xboard {

//加载各个属性对应的索引
bool CTCCResourceIndexer::Load(std::unordered_map<std::string, int>& sourceIndex) {
  auto nameIt = sourceIndex.find(AttributeLabel::DEVICE_NAME);
  auto hlTypeIt = sourceIndex.find(AttributeLabel::DEVICE_HL_TYPE);
  auto typeIt = sourceIndex.find(AttributeLabel::DEVICE_TYPE);

  auto SP_NAMEIt = sourceIndex.find(AttributeLabel::SP_NAME);
  auto niceNameIt = sourceIndex.find(AttributeLabel::SP_NICE_NAME);
  auto SP_TYPEIt = sourceIndex.find(AttributeLabel::SP_TYPE);
  auto unitIt = sourceIndex.find(AttributeLabel::UNIT);
  auto signalTypeIt = sourceIndex.find(AttributeLabel::SIGNAL_TYPE);
  auto alarmMeaningIt = sourceIndex.find(AttributeLabel::ALARM_MEANING);
  auto normalMeaningIt = sourceIndex.find(AttributeLabel::NORMAL_MEANING);
  auto mapperValueIt = sourceIndex.find(AttributeLabel::MAPPER_VALUE);

  auto OPERATORIt = sourceIndex.find(AttributeLabel::OPERATOR);
  auto OPTION_IDIt = sourceIndex.find(AttributeLabel::OPTION_ID);
  auto ALARM_LEVELIt = sourceIndex.find(AttributeLabel::ALARM_LEVEL);
  auto ALARM_THRESHOLDIt = sourceIndex.find(AttributeLabel::ALARM_THRESHOLD);
  auto START_DELAYIt = sourceIndex.find(AttributeLabel::START_DELAY);
  auto END_DELAYIt = sourceIndex.find(AttributeLabel::END_DELAY);
  auto PERIODIt = sourceIndex.find(AttributeLabel::PERIOD);
  auto ABSOLUTE_VALIt = sourceIndex.find(AttributeLabel::ABSOLUTE_VAL);
  auto RELATIVE_VALIt = sourceIndex.find(AttributeLabel::RELATIVE_VAL);
  auto HYSTERESISIt = sourceIndex.find(AttributeLabel::HYSTERESIS);

  if (nameIt == sourceIndex.end() || hlTypeIt == sourceIndex.end() || typeIt == sourceIndex.end() ||
      SP_NAMEIt == sourceIndex.end() || niceNameIt == sourceIndex.end() || SP_TYPEIt == sourceIndex.end() ||
      unitIt == sourceIndex.end() || signalTypeIt == sourceIndex.end() || alarmMeaningIt == sourceIndex.end() ||
      normalMeaningIt == sourceIndex.end() || mapperValueIt == sourceIndex.end() || OPERATORIt == sourceIndex.end() ||
      OPTION_IDIt == sourceIndex.end() || ALARM_LEVELIt == sourceIndex.end() ||
      ALARM_THRESHOLDIt == sourceIndex.end() || START_DELAYIt == sourceIndex.end() ||
      END_DELAYIt == sourceIndex.end() || PERIODIt == sourceIndex.end() || ABSOLUTE_VALIt == sourceIndex.end() ||
      RELATIVE_VALIt == sourceIndex.end() || HYSTERESISIt == sourceIndex.end())
    return false;

  m_DeviceName = nameIt->second;
  m_DeviceHLType = hlTypeIt->second;
  m_DeviceType = typeIt->second;

  m_SPName = SP_NAMEIt->second;
  m_SpNiceName = niceNameIt->second;
  m_SPType = SP_TYPEIt->second;
  m_Unit = unitIt->second;
  m_SignalType = signalTypeIt->second;
  m_AlarmMeaning = alarmMeaningIt->second;
  m_NormalMeaning = normalMeaningIt->second;
  m_mapperValue = mapperValueIt->second;
  m_alarmOperator = OPERATORIt->second;
  m_optionID = OPTION_IDIt->second;
  m_alarmLevel = ALARM_LEVELIt->second;
  m_alarmThreshold = ALARM_THRESHOLDIt->second;
  m_startDelay = START_DELAYIt->second;
  m_endDelay = END_DELAYIt->second;
  m_period = PERIODIt->second;
  m_absoluteVal = ABSOLUTE_VALIt->second;
  m_relativeVal = RELATIVE_VALIt->second;
  m_hysteresis = HYSTERESISIt->second;

  return true;
}

}  // namespace xboard
}  // namespace xbrother