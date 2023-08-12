#include "HNEP_resource_indexer.h"

#include "HNEP_define.h"

namespace xbrother {
namespace xboard {

//加载各个属性对应的索引
bool HNEPResourceIndexer::Load(std::unordered_map<std::string, int>& sourceIndex) {
  INDEXER_MEMBER_ASSIGN_1(ThirdDid)
  INDEXER_MEMBER_ASSIGN_1(DeviceName)
  INDEXER_MEMBER_ASSIGN_1(DeviceType)
  INDEXER_MEMBER_ASSIGN_1(DeviceSubType)
  INDEXER_MEMBER_ASSIGN_1(Model)
  INDEXER_MEMBER_ASSIGN_1(Brand)
  INDEXER_MEMBER_ASSIGN_1(RatedCapacity)
  INDEXER_MEMBER_ASSIGN_1(Version)
  INDEXER_MEMBER_ASSIGN_1(BeginRunTime)
  INDEXER_MEMBER_ASSIGN_1(DevDescribe)
  INDEXER_MEMBER_ASSIGN_1(ConfRemark)

  INDEXER_MEMBER_ASSIGN_1(SignalID)
  INDEXER_MEMBER_ASSIGN_1(SignalNumber)
  INDEXER_MEMBER_ASSIGN_1(SignalName)
  INDEXER_MEMBER_ASSIGN_1(SPType)
  INDEXER_MEMBER_ASSIGN_1(SPTypeName)
  INDEXER_MEMBER_ASSIGN_1(NMAlarmID)
  INDEXER_MEMBER_ASSIGN_1(ResourceID)
  // INDEXER_MEMBER_ASSIGN_1(MapperValue)
  INDEXER_MEMBER_ASSIGN_1(Operator)
  // INDEXER_MEMBER_ASSIGN_1(OptionID)
  INDEXER_MEMBER_ASSIGN_1(AlarmLevel)
  INDEXER_MEMBER_ASSIGN_1(AlarmThreshold)
  INDEXER_MEMBER_ASSIGN_1(StartDelay)
  INDEXER_MEMBER_ASSIGN_1(EndDelay)
  INDEXER_MEMBER_ASSIGN_1(Period)
  INDEXER_MEMBER_ASSIGN_1(AbsoluteVal)
  INDEXER_MEMBER_ASSIGN_1(RelativeVal)
  // INDEXER_MEMBER_ASSIGN_1(Hysteresis)
  INDEXER_MEMBER_ASSIGN_1(StorageRefTime)

  return true;
}

}  // namespace xboard
}  // namespace xbrother