#include "internal/app/event/fliter_plugin.h"

#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"

namespace xbrother {
namespace xboard {
FilterPlugin::FilterPlugin() {}

FilterPlugin::~FilterPlugin() {}

int FilterPlugin::Init() { return 0; }

int FilterPlugin::Unmarshal(const std::string &rule) {
  if (rule.empty()) return -1;
  nlohmann::json ruleJS;
  ruleJS = nlohmann::json::parse(rule);

  m_fliterRule.enable = true;
  m_fliterRule.name = ruleJS["name"].get<string>();
  m_fliterRule.displayName = ruleJS["display_name"].get<string>();
  m_fliterRule.content = ruleJS["content_tpl"].get<string>();
  m_fliterRule.level = ruleJS["level"].get<int>();

  m_fliterRule.max = ruleJS["maximum"].get<float>();
  m_fliterRule.effectMax = ruleJS["exclusive_maximum"].get<bool>();
  m_fliterRule.min = ruleJS["minimum"].get<float>();
  m_fliterRule.effectMin = ruleJS["exclusive_minimum"].get<bool>();
  m_fliterRule.fliterType = ruleJS["filter_type"].get<string>();
  m_fliterRule.threshold = ruleJS["filter_value"].get<int>();

  /**************test********************/
  m_fliterRule.enable = true;
  m_fliterRule.fliterType = "interval";
  // rules.filter.fliterType = "times";
  m_fliterRule.name = "1";
  m_fliterRule.min = 100;
  m_fliterRule.max = 99999;
  m_fliterRule.effectMax = true;
  m_fliterRule.effectMin = true;
  m_fliterRule.fliterType = "duration";
  m_fliterRule.threshold = 5;
  /**************test********************/

  m_statueEvent = std::make_shared<StatusEventPlaugin>();
  m_statueEvent->SetRule(m_fliterRule);
  return 0;
}

int FilterPlugin::Process(const SpotValue &spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURN_PASS;

  int iValue = atoi(spot.value.c_str());
  //过滤正常值
  if (iValue >= m_fliterRule.min && iValue <= m_fliterRule.max) {
    //重置定时器
    if (m_fliterRule.fliterType == "interval") {
      EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(m_timerNode);
    }
    //如果已经产生了一个错误状态事件则，恢复事件。
    return RETURN_NEXT;
  }

  if (m_fliterRule.fliterType == "times") {
    int times{1};
    times = ++m_times;
    // to do 按次数过滤
    if (times >= m_fliterRule.threshold) {
      SpotValue retSpotVaule = spot;
      retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_error;
      m_statueEvent->Process(retSpotVaule);
      m_times = 0;
    }
  } else if (m_fliterRule.fliterType == "interval") {
    // to do 按时间过滤
    if (m_timerNode == NULL) {
      m_lastValue = spot;
      auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
          m_fliterRule.threshold * 1000, FilterPlugin::TimeOutFun, this);
      m_timerNode = node;
    }
  }
  return RETURN_PASS;
}

void FilterPlugin::TimeOutFun(void *param) {
  FilterPlugin *plugin = (FilterPlugin *)param;
  plugin->m_statueEvent->Process(plugin->m_lastValue);
  plugin->m_timerNode = nullptr;
}

}  // namespace xboard
}  // namespace xbrother