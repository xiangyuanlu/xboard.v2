#pragma once
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/status_event_process.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/util/timer/timer.h"
using namespace xbrother::util;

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

 private:
  bool IsNormalValue(const std::string &value);
  int NormalProcess(const SpotValue &spot);
  int FilterByTimes(const SpotValue &spot);
  int FilterByInterval(const SpotValue &spot);

 public:
  bool m_alarm{false};
  std::shared_ptr<StatusEventProcess> m_statueEvent{nullptr};
  SpotValue m_lastValue{};
  FilterRule m_filterRule{};
  SpotValue m_testValue{};

 private:
  int64_t m_times{0};
  int64_t m_testCount{0};
  STimerNode *m_timerNode{nullptr};
};

}  // namespace xboard
}  // namespace xbrother
