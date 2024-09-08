// 缓存
#pragma once

#include "resource/indexer_macro_define.h"

namespace xbrother {
namespace xboard {

//设备信息索引，无需包含ID的索引(在设备、测点对象里已提供)
class CTCCResourceIndexer {
 public:
  CTCCResourceIndexer() = default;
  bool Load(std::unordered_map<std::string, int>& sourceIndex);

  INDEXER_MEMBER_DEFINE(ThirdDid)
  INDEXER_MEMBER_DEFINE(DeviceName)
  INDEXER_MEMBER_DEFINE(DeviceHLType)
  INDEXER_MEMBER_DEFINE(DeviceType)

  INDEXER_MEMBER_DEFINE(SPID)
  INDEXER_MEMBER_DEFINE(SPName)
  INDEXER_MEMBER_DEFINE(SpNiceName)
  INDEXER_MEMBER_DEFINE(SPType)
  INDEXER_MEMBER_DEFINE(Unit)
  INDEXER_MEMBER_DEFINE(SignalType)
  INDEXER_MEMBER_DEFINE(AlarmMeanings)
  INDEXER_MEMBER_DEFINE(NormalMeanings)
  INDEXER_MEMBER_DEFINE(ResourceID)
  INDEXER_MEMBER_DEFINE(MapperValue)

  INDEXER_MEMBER_DEFINE(Operator)
  INDEXER_MEMBER_DEFINE(OptionID)
  INDEXER_MEMBER_DEFINE(AlarmLevel)
  INDEXER_MEMBER_DEFINE(AlarmThreshold)
  INDEXER_MEMBER_DEFINE(StartDelay)
  INDEXER_MEMBER_DEFINE(EndDelay)
  INDEXER_MEMBER_DEFINE(Period)
  INDEXER_MEMBER_DEFINE(AbsoluteVal)
  INDEXER_MEMBER_DEFINE(RelativeVal)
  INDEXER_MEMBER_DEFINE(Hysteresis)

  INDEXER_MEMBER_DEFINE(SOName)
  INDEXER_MEMBER_DEFINE(SO_Manufac)
  INDEXER_MEMBER_DEFINE(SO_Model)
  INDEXER_MEMBER_DEFINE(SO_OutputCapacity)
  INDEXER_MEMBER_DEFINE(SO_OutputUnit)
  INDEXER_MEMBER_DEFINE(SO_StartTime)
};

}  // namespace xboard
}  // namespace xbrother