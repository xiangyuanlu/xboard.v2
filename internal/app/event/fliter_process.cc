#include "internal/app/event/fliter_process.h"

#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"

namespace xbrother {
namespace xboard {
FilterProcess::FilterProcess() {}

FilterProcess::~FilterProcess() {}

int FilterProcess::Init() { return 0; }

int FilterProcess::Unmarshal(const std::string &rule) {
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
  // m_filterRule.filterType = "interval";
  m_filterRule.filterType = "times";
  m_filterRule.name = "1";
  m_filterRule.min = 100;
  m_filterRule.max = 999;
  m_filterRule.effectMax = true;
  m_filterRule.effectMin = true;
  m_filterRule.threshold = 5;
  /**************test********************/

  m_statueEvent = std::make_shared<StatusEventPlugin>();
  m_statueEvent->Unmarshal(rule);
  return 0;
}

int FilterProcess::Process(const SpotValue &spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURN_PASS;

  float iValue = atof(spot.value.c_str());
  //过滤正常值
  if (iValue >= m_filterRule.min && iValue <= m_filterRule.max) {
    //重置定时器
    if (m_filterRule.filterType == "interval" && m_timerNode != nullptr) {
      EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_timerNode);
    }
    //如果已经产生了一个错误状态事件则，恢复事件。
    if (m_alarm) {
      SpotValue retSpotVaule = spot;
      retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_recover;
      m_statueEvent->Process(retSpotVaule);
      m_alarm = false;
      m_times = 0;
    }
    return RETURN_NEXT;
  }

  if (m_filterRule.filterType == "times") {
    int times{1};
    times = ++m_times;
    // to do 按次数过滤
    if (times >= m_filterRule.threshold && !m_alarm) {
      SpotValue retSpotVaule = spot;
      retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_error;
      m_statueEvent->Process(retSpotVaule);
      m_times = 0;
      m_alarm = true;
    }
  } else if (m_filterRule.filterType == "interval") {
    // to do 按时间过滤
    if (m_timerNode == nullptr && !m_alarm) {
      m_lastValue = spot;
      auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
          m_filterRule.threshold * 1000, FilterProcess::TimeOutFun, this);
      m_timerNode = node;
    }
  }
  return RETURN_PASS;
}

void FilterProcess::TimeOutFun(void *param) {
  FilterProcess *plugin = (FilterProcess *)param;
  plugin->m_statueEvent->Process(plugin->m_lastValue);
  plugin->m_timerNode = nullptr;
  plugin->m_alarm = true;
}

}  // namespace xboard
}  // namespace xbrother