#pragma once
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/eventgen_plugin.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/timer.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

class FilterPlugin : public IProcessor {
 public:
  FilterPlugin();
  ~FilterPlugin();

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
  std::shared_ptr<StatusEventPlaugin> m_statueEvent;
  SpotValue m_lastValue{};
  FilterRule m_fliterRule{};

 private:
  int m_times{0};
  STimerNode *m_timerNode{nullptr};
};

}  // namespace xboard
}  // namespace xbrother
