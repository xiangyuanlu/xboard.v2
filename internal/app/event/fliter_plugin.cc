#include "internal/app/event/fliter_plugin.h"

#include "internal/app/event/event_app.h"
#include "internal/app/event/eventgen_plugin.h"

namespace xbrother {
namespace xboard {

FilterPlugin::FilterPlugin() {}

FilterPlugin::~FilterPlugin() {}

int FilterPlugin::Process(const SpotValue &spot, const Rules &rules) {
  return Filter(spot, rules);
}

bool FilterPlugin::Filter(const SpotValue &spot, const Rules &rules) {
  bool nextStep{false};
  int iValue = atoi(spot.value.c_str());
  //过滤正常值
  if (iValue >= rules.filter.min && iValue <= rules.filter.max) {
    if (rules.filter.type == "interval") {
      auto it = m_mapInterval.find(spot.resource_id);
      if (it != m_mapInterval.end()) {
        EventApp::GetInstance()->GetTimerMgr()->RemoveTimer(it->second);
        m_mapInterval.erase(it);
      }
    }
    return false;
  }

  if (rules.filter.fliterType == "times") {
    int times{1};
    auto it = m_mapTimes.find(spot.resource_id);
    if (it == m_mapTimes.end()) {
      m_mapTimes[spot.resource_id] = times;
    } else {
      times = ++it->second;
    }
    // to do 按次数过滤
    if (times >= rules.filter.threshold) {
      ProcessorRegister<IProcessor, StatusEventPlaugin> StatusEventPlaugin(
          STATEEVENT);
      IProcessor *proc =
          ProcessorFactory<IProcessor>::Instance().GetProcessor(STATEEVENT);
      proc->Process(spot, rules);
      nextStep = true;
    }
  } else if (rules.filter.fliterType == "interval") {
    // to do 按时间过滤
    auto it = m_mapInterval.find(spot.resource_id);
    if (it == m_mapInterval.end()) {
      std::pair<SpotValue, Rules> param(spot, rules);
      SpotValue testSpot = spot;
      string a = "filterplugin";
      auto node = EventApp::GetInstance()->GetTimerMgr()->AddTimer(
          rules.filter.threshold * 1000, FilterPlugin::TimeOutFun,
          (char *)a.c_str());
      m_mapInterval[spot.resource_id] = node;
    }
    /*auto curTime = std::chrono::system_clock::now();
    auto duration =
        std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastTime);
    if (duration >= rule.times) nextStep = true;
    m_lastTime = std::chrono::system_clock::now();*/
  }
  return nextStep;
}

void FilterPlugin::TimeOutFun(void *param) {
  ProcessorRegister<IProcessor, StatusEventPlaugin> StatusEventPlaugin(
      STATEEVENT);
  IProcessor *proc =
      ProcessorFactory<IProcessor>::Instance().GetProcessor(STATEEVENT);

  SpotValue paseParam;  // = *(SpotValue *)param;
  Rules rule;
  // std::pair<SpotValue, Rules> real = *(std::pair<SpotValue, Rules> *)param;
  // SpotValue realSpot = *(SpotValue *)param;
  printf("---TimeOutFun:%s\n", (char *)param);
  // auto it = m_mapParam.find();
  std::pair<SpotValue, Rules> reParam;
  // int a = *(int *)param;
  proc->Process(reParam.first, reParam.second);
}

}  // namespace xboard
}  // namespace xbrother