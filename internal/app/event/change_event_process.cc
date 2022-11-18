#include "internal/app/event/change_event_process.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"

namespace xbrother {
namespace xboard {
int ChangeEventProcess::Process(const SpotValue& spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURN_PASS;
  //第一次直接过
  if (m_lastValue.value.empty()) {
    m_lastValue = spot;
    return RETURN_PASS;
  }
  SpotValue lastVaule = m_lastValue;
  if (lastVaule.value == spot.value) {
    return RETURN_PASS;
  }

  EventInfo eventInfo;
  BaseRuleInfo ruleInfo;
  ruleInfo.ruleID = m_changeRule.name;
  ruleInfo.name = m_changeRule.displayName;
  ruleInfo.level = m_changeRule.level;
  ruleInfo.threshold = 0;
  AssemblyInfo::AssemblyChangeEventInfo(spot, eventInfo, ruleInfo);
  EventApp::GetInstance()->AddEvent(eventInfo);
  return 0;
}

int ChangeEventProcess::Unmarshal(const std::string& rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);
  m_changeRule.enable = true;
  m_changeRule.name = ruleJS["name"].get<string>();
  m_changeRule.displayName = ruleJS["display_name"].get<string>();
  m_changeRule.content = ruleJS["content_tpl"].get<string>();
  m_changeRule.level = ruleJS["level"].get<int>();
}
}  // namespace xboard
}  // namespace xbrother
