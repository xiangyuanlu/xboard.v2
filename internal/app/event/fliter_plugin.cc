#include "internal/app/event/fliter_plugin.h"

#include "internal/app/event/event_app.h"

namespace xbrother {
namespace xboard {
FilterPlugin::FilterPlugin() {}

FilterPlugin::~FilterPlugin() {}

int FilterPlugin::Init() { return 0; }

void FilterPlugin::SetRule(const FilterRule &rule) {
  m_fliterRule = rule;
  m_statueEvent = std::make_shared<StatusEventPlaugin>();
  m_statueEvent->SetRule(rule);
}

int FilterPlugin::Process(const SpotValue &spot) { return Filter(spot); }

int FilterPlugin::Filter(const SpotValue &spot) {
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  // 1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  if (valueType == "string") return RETURN_PASS;

  int iValue = atoi(spot.value.c_str());
  //过滤正常值
  if (iValue >= m_fliterRule.min && iValue <= m_fliterRule.max) {
    //重置定时器
    if (m_fliterRule.type == "interval") {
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