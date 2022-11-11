#pragma once
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/status_event_plugin.h"
#include "internal/app/event/timer.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

class FilterProcess : public IProcessor {
 public:
  FilterProcess();
  ~FilterProcess();

  //初始化
  int Init() override;
  //
  int Unmarshal(const std::string &rule) override;
  //处理
  int Process(const SpotValue &spot) override;

 public:
  //定时器回调
  static void TimeOutFun(void *param);

 public:
  bool m_alarm{false};
  std::shared_ptr<StatusEventPlugin> m_statueEvent{nullptr};
  SpotValue m_lastValue{};
  FilterRule m_filterRule{};

 private:
  int m_times{0};
  STimerNode *m_timerNode{nullptr};
};

}  // namespace xboard
}  // namespace xbrother
