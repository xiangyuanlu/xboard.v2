#include "internal/app/event/status_event_plugin.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/sole.hpp"

namespace xbrother {
namespace xboard {

int StatusEventPlugin::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);

  m_filterRule.enable = true;
  m_filterRule.name = ruleJS["name"].get<string>();
  m_filterRule.displayName = ruleJS["display_name"].get<string>();
  m_filterRule.content = ruleJS["content_tpl"].get<string>();
  m_filterRule.level = ruleJS["level"].get<int>();

  m_filterRule.max = ruleJS["maximum"].get<float>();
  m_filterRule.effectMax = ruleJS["exclusive_maximum"].get<bool>();
  m_filterRule.min = ruleJS["minimum"].get<float>();
  m_filterRule.effectMin = ruleJS["exclusive_minimum"].get<bool>();
  m_filterRule.filterType = ruleJS["filter_type"].get<string>();
  m_filterRule.threshold = ruleJS["filter_value"].get<int>();

  /**************test********************/
  m_filterRule.enable = true;
  m_filterRule.filterType = "interval";
  // rules.filter.filterType = "times";
  m_filterRule.name = "1";
  m_filterRule.min = 0;
  m_filterRule.max = 999;
  m_filterRule.effectMax = true;
  m_filterRule.effectMin = true;
  m_filterRule.threshold = 5;
  /**************test********************/
  return 0;
}
//状态事件判断
int StatusEventPlugin::Process(const SpotValue& spot) {
  //  1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  // auto valueType =
  //     EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // if (valueType == "string") return 0;

  bool reCover{false};
  bool errorEvent{false};
  // 2.Resource status 由非ResourceStatus_error 变成 error；
  //生成告警事件ResourceStatus_error，并保存；
  // 3.Resource status 由ResourceStatus_error 变成 非error；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；
  State state;
  ResourceInfo resInfo;
  EventInfo eventInfo;

  state.createtime = std::time(nullptr);
  state.snapshot = spot.value;
  state.threshold = std::to_string(m_filterRule.threshold);
  state.description = "测点值不在正常范围内";

  // state.extends;
  resInfo.location = "Status";
  resInfo.locationDisplayName = "状态事件";
  resInfo.deviceType = "";
  resInfo.name = "状态事件";

  sole::uuid uid = sole::uuid4();
  std::string strUuid = uid.str();
  strUuid.erase(std::remove(strUuid.begin(), strUuid.end(), '-'),
                strUuid.end());
  eventInfo.guid = strUuid;
  eventInfo.ruleId = m_filterRule.name;
  eventInfo.resourceId = spot.resource_id;
  eventInfo.roundCycle.push_back(state);
  eventInfo.lifeCycle.push_back(state);
  eventInfo.systemType = "au02";
  eventInfo.level = Level(m_filterRule.level);
  eventInfo.type = Type::Error;
  eventInfo.category = Category::Alarm;
  eventInfo.subCategory = SubCategory::RecoverableAlarm;
  eventInfo.produceReason = ProduceReason::ProduceReasonUnknown;
  eventInfo.suggest = "";
  eventInfo.labels = "";
  if (spot.reserve1 == StatusEvenState::ResourceStatus_error) {
    state.description = "ResourceStatus_Error";
    state.status = Status::Born;
    errorEvent = true;
    // eventInfo.extends;
    std::cout << "make a status event:" << strUuid << std::endl;
  } else {
    state.description = "ResourceStatus_Recover";
    state.status = Status::Recover;
    reCover = true;
    // eventInfo.extends;
    std::cout << "recover a status event---:" << strUuid << std::endl;
  }

  m_mapLastValue = spot;
  if (errorEvent) {
    m_eventID = strUuid;
    EventApp::GetInstance()->AddEvent(eventInfo);
  } else if (reCover) {
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
  }
  return 0;
}
}  // namespace xboard
}  // namespace xbrother
