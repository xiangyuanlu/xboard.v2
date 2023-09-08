#include "internal/app/event/processors/fliter_process.h"

#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {
FilterProcess::FilterProcess() {}

FilterProcess::~FilterProcess() {}

int FilterProcess::Init() { return 0; }

int FilterProcess::Unmarshal(const std::string &rule) {
  if (rule.empty()) return RETURN_PASS;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);

  m_filterRule.enable = true;
  m_filterRule.id = ruleJS["name"].get<string>();
  m_filterRule.displayName = ruleJS["display_name"].get<string>();
  m_filterRule.content = ruleJS["content_tpl"].get<string>();
  m_filterRule.level = ruleJS["level"].get<int>();

  m_filterRule.max = ruleJS["maximum"].get<float>();
  // m_filterRule.effectMax = ruleJS["exclusive_maximum"].get<bool>();
  m_filterRule.min = ruleJS["minimum"].get<float>();
  // m_filterRule.effectMin = ruleJS["exclusive_minimum"].get<bool>();
  m_filterRule.filterType = ruleJS["filter_type"].get<string>();
  m_filterRule.threshold = ruleJS["filter_value"].get<int>();
  if (ruleJS.contains("extends")) {
    m_filterRule.extends = ruleJS["extends"].get<string>();
  }

  m_statueEvent = std::make_shared<StatusEventProcess>();
  m_statueEvent->Unmarshal(rule);
  return RETURN_NEXT;
}

int FilterProcess::Process(const SpotValue &spot) {
  //  1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  auto valueType = EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return RETURN_PASS;

  //过滤正常值
  if (IsNormalValue(spot.value)) {
    return NormalProcess(spot);
  }

  if (m_filterRule.filterType == "times") {
    FilterByTimes(spot);
  } else if (m_filterRule.filterType == "interval") {
    FilterByInterval(spot);
  }
  return RETURN_PASS;
}

bool FilterProcess::IsNormalValue(const std::string &value) {
  float fValue = atof(value.c_str());
  if (fValue >= m_filterRule.min && fValue <= m_filterRule.max) return true;
  return false;
}

int FilterProcess::NormalProcess(const SpotValue &spot) {
  if (m_filterRule.filterType == "interval" && m_timerNode != NULL) {
    EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_timerNode);
    m_timerNode = NULL;
  }
  //如果已经产生了一个错误状态事件,则恢复事件。
  if (m_alarm) {
    SpotValue retSpotVaule = spot;
    retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_recover;
    m_statueEvent->Process(retSpotVaule);
    m_alarm = false;
    m_times = 0;
  }
  return RETURN_NEXT;
}

int FilterProcess::FilterByTimes(const SpotValue &spot) {
  // 按次数过滤
  if (++m_times >= m_filterRule.threshold && !m_alarm) {
    SpotValue retSpotVaule = spot;
    retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_error;
    m_statueEvent->Process(retSpotVaule);
    m_times = 0;
    m_alarm = true;
  }
  return RETURN_PASS;
}

int FilterProcess::FilterByInterval(const SpotValue &spot) {
  //按时间过滤
  if (m_timerNode == NULL && !m_alarm) {
    auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(m_filterRule.threshold * 1000,
                                                                 FilterProcess::TimeOutFun, this);
    m_timerNode = node;
    m_lastValue = spot;
  }
  return RETURN_PASS;
}

void FilterProcess::TimeOutFun(void *param) {
  FilterProcess *plugin = (FilterProcess *)param;
  plugin->m_statueEvent->Process(plugin->m_lastValue);
  plugin->m_timerNode = NULL;
  plugin->m_alarm = true;
}

}  // namespace xboard
}  // namespace xbrother