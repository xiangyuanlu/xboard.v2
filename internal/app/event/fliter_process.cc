#include "internal/app/event/fliter_process.h"

#include <nlohmann/json.hpp>

#include "internal/app/event/event_app.h"
#include "pkg/util/log/log.h"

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
  /*unsigned seed;
  seed = time(0);
  srand(seed);
  seed = seed % 10 + 5;
  m_filterRule.enable = true;
  // m_filterRule.filterType = "interval";
  m_filterRule.filterType = "times";
  m_filterRule.min = 70;
  m_filterRule.max = 999;
  m_filterRule.effectMax = true;
  m_filterRule.effectMin = true;
  m_filterRule.threshold = seed;
  m_filterRule.level = Level::Emergency;*/
  /**************test********************/

  m_statueEvent = std::make_shared<StatusEventProcess>();
  m_statueEvent->Unmarshal(rule);
  return 0;
}

int FilterProcess::Process(const SpotValue &spot) {
  //  1.	非val类型（string）的直接过；在事件过滤器里面过滤会比较方便
  auto valueType =
      EventApp::GetInstance()->GetSpotManager()->GetVualeType(spot.resource_id);
  if (valueType == "string") return RETURN_PASS;

  // std::cout << "last vaule:" << m_testValue.resource_id
  //           << " ,now value:" << spot.resource_id << std::endl;
  m_testValue = spot;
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
  // Info("rid:{},value:{},times:{},flag:{}", spot.resource_id, spot.value,
  //     m_times, m_alarm);
  if (++m_times >= m_filterRule.threshold && !m_alarm) {
    // Info("make status event:{}", spot.resource_id);
    SpotValue retSpotVaule = spot;
    retSpotVaule.reserve1 = StatusEvenState::ResourceStatus_error;
    m_statueEvent->Process(retSpotVaule);
    m_times = 0;
    m_alarm = true;
  }
  /********test************/
  /*else {
    m_testCount++;
    if (m_testCount >= 10) {
      // Info("reset alarm:{}", spot.resource_id);
      m_testCount = 0;
      m_alarm = false;
    }
  }*/
  /********test************/
  return RETURN_PASS;
}

int FilterProcess::FilterByInterval(const SpotValue &spot) {
  //按时间过滤
  if (m_timerNode == NULL && !m_alarm) {
    auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
        m_filterRule.threshold * 1000, FilterProcess::TimeOutFun, this);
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