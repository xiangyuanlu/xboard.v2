#include "internal/app/event/change_event_process.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/app/event/event_option_db_helper.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {
int ChangeEventProcess::Process(const SpotValue& spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURE_FINISH;
  //第一次直接过
  if (m_lastValue.value.empty()) {
    m_lastValue = spot;
    return RETURE_FINISH;
  }
  SpotValue lastVaule = m_lastValue;
  if (lastVaule.value == spot.value) {
    return RETURE_FINISH;
  }

  EventInfo eventInfo;
  EventBaseInfo baseInfo;
  baseInfo.ruleID = m_changeRule.name;
  baseInfo.name = m_changeRule.name;
  baseInfo.level = Level(m_changeRule.level);
  baseInfo.threshold = 0;
  baseInfo.type = Type::Event1;
  baseInfo.status = Status::Born;
  baseInfo.description = m_changeRule.content;
  AssemblyInfo::AssemblyChangeEventInfo(spot, eventInfo, baseInfo);
  EventApp::GetInstance()->AddEvent(eventInfo);
  m_lastValue = spot;
  // std::cout << "make change event:" << m_lastValue.resource_id << std::endl;
  // Info("make change event:{},{}", eventInfo.guid, m_lastValue.resource_id);
  return RETURE_FINISH;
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

  /*******test********/
  /*m_changeRule.content = "变化算法/事件";
  m_changeRule.type = Type::Event1;*/
  /*******test********/
}
}  // namespace xboard
}  // namespace xbrother
