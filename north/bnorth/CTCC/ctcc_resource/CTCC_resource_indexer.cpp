#include "CTCC_resource_indexer.h"

namespace xbrother {
namespace xboard {

bool CTCCResourceIndexer::Load(std::unordered_map<std::string, int>& sourceIndex) {
  // auto nameIt = sourceIndex.find(MapperLabel::DEVICE_NAME);
  // auto hlTypeIt = sourceIndex.find(MapperLabel::DEVICE_HL_TYPE);
  // auto typeIt = sourceIndex.find(MapperLabel::DEVICE_TYPE);

  // auto nameIt = sourceIndex.find(MapperLabel::SP_NAME);
  // auto niceNameIt = sourceIndex.find(MapperLabel::SP_NICE_NAME);
  // auto typeIt = sourceIndex.find(MapperLabel::SP_TYPE);
  // auto unitIt = sourceIndex.find(MapperLabel::UNIT);
  // auto signalTypeIt = sourceIndex.find(MapperLabel::SIGNAL_TYPE);
  // auto alarmMeaningIt = sourceIndex.find(MapperLabel::ALARM_MEANING);
  // auto normalMeaningIt = sourceIndex.find(MapperLabel::NORMAL_MEANING);
  // auto mapperValueIt = sourceIndex.find(MapperLabel::MAPPER_VALUE);
  // if (nameIt == sourceIndex.end() || niceNameIt == sourceIndex.end() || typeIt == sourceIndex.end() ||
  //     unitIt == sourceIndex.end() || signalTypeIt == sourceIndex.end() || alarmMeaningIt == sourceIndex.end() ||
  //     normalMeaningIt == sourceIndex.end() || mapperValueIt == sourceIndex.end())
  //   return false;
  // m_SPName = nameIt->second;
  // m_SpNiceName = niceNameIt->second;
  // m_SPType = typeIt->second;
  // m_Unit = unitIt->second;
  // m_SignalType = signalTypeIt->second;
  // m_AlarmMeaning = alarmMeaningIt->second;
  // m_NormalMeaning = normalMeaningIt->second;
  // m_mapperValue = mapperValueIt->second;
  return true;
}

}  // namespace xboard
}  // namespace xbrother