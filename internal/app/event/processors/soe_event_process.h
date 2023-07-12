#pragma once
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processors/processor.h"

namespace xbrother {
namespace xboard {

// SOE事件生成器
class SOEEventProcess : public IProcessor {
 public:
  SOEEventProcess() {}
  ~SOEEventProcess() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; }
  //处理
  int Process(const SpotValue& spot) override;

  int Stop() override { return 0; }
};

}  // namespace xboard
}  // namespace xbrother
