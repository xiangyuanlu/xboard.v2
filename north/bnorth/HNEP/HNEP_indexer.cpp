#include "HNEP_indexer.h"

#include "HNEP_define.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

using namespace hnep;

bool HNEPDeviceIndexer::Load() {
  const auto& header2index = ResourceMgr::GetInstance()->GetResourceIndex().GetDeviceIndexs();
  auto nameIt = header2index.find(AttributeLabel::DEVICE_NAME);
  auto hlTypeIt = header2index.find(AttributeLabel::DEVICE_HL_TYPE);
  auto typeIt = header2index.find(AttributeLabel::DEVICE_TYPE);
  if (nameIt == header2index.end() || hlTypeIt == header2index.end() || typeIt == header2index.end()) return false;
  m_DeviceName = nameIt->second;
  m_DeviceHLType = hlTypeIt->second;
  m_DeviceType = typeIt->second;
  return true;
}

bool HNEPSpotIndexer::Load() {
  const auto& header2index = ResourceMgr::GetInstance()->GetResourceIndex().GetSpotStoredIndexs();
  auto nameIt = header2index.find(AttributeLabel::SP_NAME);
  auto niceNameIt = header2index.find(AttributeLabel::SP_NICE_NAME);
  auto typeIt = header2index.find(AttributeLabel::SP_TYPE);
  auto unitIt = header2index.find(AttributeLabel::UNIT);
  auto signalTypeIt = header2index.find(AttributeLabel::SIGNAL_TYPE);
  auto alarmMeaningIt = header2index.find(AttributeLabel::ALARM_MEANING);
  auto normalMeaningIt = header2index.find(AttributeLabel::NORMAL_MEANING);
  auto mapperValueIt = header2index.find(AttributeLabel::MAPPER_VALUE);
  if (nameIt == header2index.end() || niceNameIt == header2index.end() || typeIt == header2index.end() ||
      unitIt == header2index.end() || signalTypeIt == header2index.end() || alarmMeaningIt == header2index.end() ||
      normalMeaningIt == header2index.end() || mapperValueIt == header2index.end())
    return false;
  m_SPName = nameIt->second;
  m_SpNiceName = niceNameIt->second;
  m_SPType = typeIt->second;
  m_Unit = unitIt->second;
  m_SignalType = signalTypeIt->second;
  m_AlarmMeaning = alarmMeaningIt->second;
  m_NormalMeaning = normalMeaningIt->second;
  m_mapperValue = mapperValueIt->second;
  return true;
}

bool HNEPIndexer::Load() { return m_deviceIndexer.Load() && m_spotIndexer.Load(); }

}  // namespace xboard
}  // namespace xbrother