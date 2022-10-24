#pragma once
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "internal/app/event/event_struct.h"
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
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string &name) override { return 0; }
  //处理
  int Process(const SpotValue &spot, const Rules &rules) override;

 public:
  //定时器回调
  static void TimeOutFun(void *param);

 private:
  int Filter(const SpotValue &spot, const Rules &rules);

 private:
  std::unordered_map<std::string, int> m_mapTimes;
  std::unordered_map<std::string, STimerNode *> m_mapInterval;
  std::unordered_map<std::string, SpotValue> m_mapLastVaule;
};

}  // namespace xboard
}  // namespace xbrother
