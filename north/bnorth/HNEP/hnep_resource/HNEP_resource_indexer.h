// 缓存索引信息(TODO:使用宏定义)
#pragma once

#include "resource/indexer_macro_define.h"

namespace xbrother {
namespace xboard {

//设备信息索引，无需包含ID的索引(在设备、测点对象里已提供)
class HNEPResourceIndexer {
 public:
  HNEPResourceIndexer() = default;
  bool Load(std::unordered_map<std::string, int>& sourceIndex);

  INDEXER_MEMBER_DEFINE(ThirdDid)
  INDEXER_MEMBER_DEFINE(DeviceName)
  INDEXER_MEMBER_DEFINE(DeviceType)
  INDEXER_MEMBER_DEFINE(DeviceSubType)
  INDEXER_MEMBER_DEFINE(Model)
  INDEXER_MEMBER_DEFINE(Brand)
  INDEXER_MEMBER_DEFINE(RatedCapacity)
  INDEXER_MEMBER_DEFINE(Version)
  INDEXER_MEMBER_DEFINE(BeginRunTime)
  INDEXER_MEMBER_DEFINE(DevDescribe)
  INDEXER_MEMBER_DEFINE(ConfRemark)

  INDEXER_MEMBER_DEFINE(SignalID)
  INDEXER_MEMBER_DEFINE(SignalNumber)
  INDEXER_MEMBER_DEFINE(SignalName)
  INDEXER_MEMBER_DEFINE(SPType)
  INDEXER_MEMBER_DEFINE(SPTypeName)
  INDEXER_MEMBER_DEFINE(NMAlarmID)
  INDEXER_MEMBER_DEFINE(ResourceID)
  // INDEXER_MEMBER_DEFINE(MapperValue)
  INDEXER_MEMBER_DEFINE(Operator)
  // INDEXER_MEMBER_DEFINE(OptionID)
  INDEXER_MEMBER_DEFINE(AlarmLevel)
  INDEXER_MEMBER_DEFINE(AlarmThreshold)
  INDEXER_MEMBER_DEFINE(StartDelay)
  INDEXER_MEMBER_DEFINE(EndDelay)
  INDEXER_MEMBER_DEFINE(Period)
  INDEXER_MEMBER_DEFINE(AbsoluteVal)
  INDEXER_MEMBER_DEFINE(RelativeVal)
  // INDEXER_MEMBER_DEFINE(Hysteresis)
  INDEXER_MEMBER_DEFINE(StorageRefTime)
};

}  // namespace xboard
}  // namespace xbrother