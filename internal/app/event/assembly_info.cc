#include "internal/app/event/assembly_info.h"

#include <ctime>

#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {
void AssemblyInfo::AssemblyBaseInfo(const SpotValue &spot, EventInfo &eventInfo,
                                    const BaseRuleInfo &base) {
  State state;
  state.createtime = std::time(nullptr);
  state.snapshot = spot.value;
  state.threshold = std::to_string(base.threshold);
  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.resourceId = spot.resource_id;
  eventInfo.level = Level(base.level);
  eventInfo.guid = strUuid;
  eventInfo.ruleId = base.name;
  eventInfo.roundCycle.push_back(state);
  eventInfo.lifeCycle.push_back(state);
  eventInfo.systemType = "au02";
  eventInfo.level = Level::Emergency;
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
}

void AssemblyInfo::AssemblyStatusEventInfo(const SpotValue &spot,
                                           EventInfo &eventInfo,
                                           const BaseRuleInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
  ResourceInfo resInfo;
  resInfo.location = "Status";
  resInfo.locationDisplayName = "状态事件";
  resInfo.deviceType = "";
  resInfo.name = "状态事件";
  eventInfo.resourceInfo = resInfo;
  if (spot.reserve1 == StatusEvenState::ResourceStatus_error) {
    eventInfo.lifeCycle.back().description = "ResourceStatus_Error";
    eventInfo.lifeCycle.back().status = Status::Born;
  } else {
    eventInfo.lifeCycle.back().description = "ResourceStatus_Recover";
    eventInfo.lifeCycle.back().status = Status::Recover;
  }
}

void AssemblyInfo::AssemblyLoseEventInfo(const SpotValue &spot,
                                         EventInfo &eventInfo,
                                         const BaseRuleInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
  ResourceInfo resInfo;
  resInfo.location = "Lose";
  resInfo.locationDisplayName = "丢失事件";
  resInfo.deviceType = "au02";
  resInfo.name = "丢失事件";
  eventInfo.resourceInfo = resInfo;
}

void AssemblyInfo::AssemblyThresholdEventInfo(const SpotValue &spot,
                                              EventInfo &eventInfo,
                                              const BaseRuleInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
  ResourceInfo resInfo;
  // state.extends;
  resInfo.location = "threshold";
  resInfo.locationDisplayName = "threshold";
  resInfo.deviceType = "threshold";
  resInfo.name = "阈值事件";
  eventInfo.resourceInfo = resInfo;
}

void AssemblyInfo::AssemblyChangeEventInfo(const SpotValue &spot,
                                           EventInfo &eventInfo,
                                           const BaseRuleInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
  ResourceInfo resInfo;
  eventInfo.lifeCycle.back().description = "change";
  resInfo.location = "Change";
  resInfo.locationDisplayName = "变化算法";
  resInfo.deviceType = "Change";
  resInfo.name = "变化算法";
  eventInfo.resourceInfo = resInfo;
}

}  // namespace xboard
}  // namespace xbrother
