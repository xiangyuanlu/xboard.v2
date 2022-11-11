#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/timer.h"

namespace xbrother {
namespace xboard {
//变化算法事件生成器
class ChangeEventPlugin : public IProcessor {
 public:
  ChangeEventPlugin() {}
  ~ChangeEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

 private:
  ChangeRule m_changeRule{};
  SpotValue m_lastValue{};
};

}  // namespace xboard
}  // namespace xbrother
