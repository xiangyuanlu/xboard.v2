#include "CTCC_resource_indexer.h"

#include "CTCC_define.h"

namespace xbrother {
namespace xboard {

//加载各个属性对应的索引
bool CTCCResourceIndexer::Load(std::unordered_map<std::string, int>& sourceIndex) {
  INDEXER_MEMBER_ASSIGN_1(ThirdDid)
  INDEXER_MEMBER_ASSIGN_1(DeviceName)
  INDEXER_MEMBER_ASSIGN_1(DeviceHLType)
  INDEXER_MEMBER_ASSIGN_1(DeviceType)

  INDEXER_MEMBER_ASSIGN_1(SPID)
  INDEXER_MEMBER_ASSIGN_1(SPName)
  INDEXER_MEMBER_ASSIGN_1(SpNiceName)
  INDEXER_MEMBER_ASSIGN_1(SPType)
  INDEXER_MEMBER_ASSIGN_1(Unit)
  INDEXER_MEMBER_ASSIGN_1(SignalType)
  INDEXER_MEMBER_ASSIGN_1(AlarmMeanings)
  INDEXER_MEMBER_ASSIGN_1(NormalMeanings)
  INDEXER_MEMBER_ASSIGN_1(ResourceID)
  INDEXER_MEMBER_ASSIGN_1(MapperValue)

  INDEXER_MEMBER_ASSIGN_1(Operator)
  INDEXER_MEMBER_ASSIGN_1(OptionID)
  INDEXER_MEMBER_ASSIGN_1(AlarmLevel)
  INDEXER_MEMBER_ASSIGN_1(AlarmThreshold)
  INDEXER_MEMBER_ASSIGN_1(StartDelay)
  INDEXER_MEMBER_ASSIGN_1(EndDelay)
  INDEXER_MEMBER_ASSIGN_1(Period)
  INDEXER_MEMBER_ASSIGN_1(AbsoluteVal)
  INDEXER_MEMBER_ASSIGN_1(RelativeVal)
  INDEXER_MEMBER_ASSIGN_1(Hysteresis)

  INDEXER_MEMBER_ASSIGN_1(SOName)
  INDEXER_MEMBER_ASSIGN_1(SO_Manufac)
  INDEXER_MEMBER_ASSIGN_1(SO_Model)
  INDEXER_MEMBER_ASSIGN_1(SO_OutputCapacity)
  INDEXER_MEMBER_ASSIGN_1(SO_OutputUnit)
  INDEXER_MEMBER_ASSIGN_1(SO_StartTime)

  return true;
}

}  // namespace xboard
}  // namespace xbrother