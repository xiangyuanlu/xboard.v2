#pragma once
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "../event_struct.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/util/timer/timer.h"
#include "processor.h"
#include "status_event_process.h"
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

  int Stop() override { return 0; }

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

 private:
  int64_t m_times{0};
  STimerNode *m_timerNode{nullptr};
};

}  // namespace xboard
}  // namespace xbrother
