#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processors/processor.h"

namespace xbrother {
namespace xboard {
//变化算法事件生成器
class ChangeEventProcess : public IProcessor {
 public:
  ChangeEventProcess() {}
  ~ChangeEventProcess() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

  int Stop() override { return 0; }

 private:
  ChangeRule m_changeRule{};
  SpotValue m_lastValue{};
};

}  // namespace xboard
}  // namespace xbrother
