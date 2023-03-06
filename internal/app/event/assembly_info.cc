#include "internal/app/event/assembly_info.h"

#include <ctime>

#include "internal/app/event/event_app.h"
#include "pkg/util/uuid/sole.hpp"

namespace xbrother {
namespace xboard {
void AssemblyInfo::AssemblyBaseInfo(const SpotValue &spot, EventInfo &eventInfo,
                                    const EventBaseInfo &base) {
  SpotResource spotRescoure;
  EventApp::GetInstance()->GetSpotManager()->GetSpotResource(spot.resource_id,
                                                             spotRescoure);
  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());

  // State state;
  eventInfo.state.createtime = std::time(nullptr);             //产生时间
  eventInfo.state.confrimtime = 0;                             //确认时间
  eventInfo.state.processor = "";                              //处理人
  eventInfo.state.recovetime = 0;                              //恢复时间
  eventInfo.state.description = "";                            //确认描述
  eventInfo.state.snapshot = spot.value;                       //触发值
  eventInfo.state.threshold = std::to_string(base.threshold);  //告警阈值
  eventInfo.state.status = base.status;  //确认状态(产生或者恢复)

  // event
  eventInfo.resourceId = spot.resource_id;  //测点id
  eventInfo.level = base.level;             //告警等级
  eventInfo.guid = strUuid;                 //事件uuid
  eventInfo.ruleId = base.name;             //规则id
  eventInfo.type = base.type;               //告警类型

  eventInfo.systemType = "au02";
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  if (base.description.empty()) {  //告警描述 //{测点名称}{告警类型}
    std::string typeName = EventApp::GetInstance()->GetAlarmTypeName(eventInfo.type);
    eventInfo.description = spotRescoure.spotName + typeName;
  } else {
    eventInfo.description = base.description;
  }
  eventInfo.suggest = "";
  eventInfo.labels = "";

  // ResourceInfo
  eventInfo.resourceInfo.location =
      spotRescoure.local;  //告警位置（设备名字+上级名字）
  eventInfo.resourceInfo.locationDisplayName = "";
  eventInfo.resourceInfo.deviceID = spotRescoure.deviceID;
  eventInfo.resourceInfo.name = spotRescoure.deviceName;  //监控对象（设备名字）
}

void AssemblyInfo::AssemblyStatusEventInfo(const SpotValue &spot,
                                           EventInfo &eventInfo,
                                           const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyLoseEventInfo(const SpotValue &spot,
                                         EventInfo &eventInfo,
                                         const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyThresholdEventInfo(const SpotValue &spot,
                                              EventInfo &eventInfo,
                                              const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

void AssemblyInfo::AssemblyChangeEventInfo(const SpotValue &spot,
                                           EventInfo &eventInfo,
                                           const EventBaseInfo &base) {
  AssemblyBaseInfo(spot, eventInfo, base);
}

}  // namespace xboard
}  // namespace xbrother
