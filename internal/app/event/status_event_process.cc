#include "internal/app/event/status_event_process.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int StatusEventProcess::Unmarshal(const std::string& rule) {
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
  /*m_filterRule.enable = true;
  // m_filterRule.filterType = "interval";
  m_filterRule.filterType = "times";
  m_filterRule.name = "有效性算法";
  m_filterRule.min = 70;
  m_filterRule.max = 999;
  m_filterRule.effectMax = true;
  m_filterRule.effectMin = true;
  m_filterRule.threshold = 5;
  m_filterRule.level = Level::Emergency;
  m_filterRule.type = Type::Error;
  m_filterRule.content = "有效性算法/告警";*/
  /**************test********************/
  return 0;
}
//状态事件判断
int StatusEventProcess::Process(const SpotValue& spot) {
  //  1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return 0;

  bool reCover{false};
  bool errorEvent{false};
  // 2.Resource status 由非ResourceStatus_error 变成 error；
  //生成告警事件ResourceStatus_error，并保存；
  // 3.Resource status 由ResourceStatus_error 变成 非error；
  //生成告警恢复事件ResourceStatus_ready，并删除原告警事件；

  EventInfo eventInfo;
  EventBaseInfo baseInfo;
  baseInfo.level = Level(m_filterRule.level);
  baseInfo.name = m_filterRule.name;
  baseInfo.ruleID = m_filterRule.name;
  baseInfo.threshold = m_filterRule.threshold;
  if (spot.reserve1 == StatusEvenState::ResourceStatus_error) {
    baseInfo.status = Status::Born;
    errorEvent = true;
  } else {
    baseInfo.status = Status::Recover;
    reCover = true;
  }
  baseInfo.description = m_filterRule.content;
  baseInfo.type = Type::Error;
  AssemblyInfo::AssemblyStatusEventInfo(spot, eventInfo, baseInfo);

  m_mapLastValue = spot;
  if (errorEvent) {
    m_eventID = eventInfo.guid;
    EventApp::GetInstance()->AddEvent(eventInfo);
    //Info("make status event:{},{}", eventInfo.guid, spot.resource_id);
  } else if (reCover) {
    EventApp::GetInstance()->DelEvent(m_eventID);
    EventApp::GetInstance()->AddEvent(eventInfo);
    //Info("recover status event:{},{}", eventInfo.guid, spot.resource_id);
  }
  return 0;
}
}  // namespace xboard
}  // namespace xbrother
