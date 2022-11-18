#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/timer.h"

namespace xbrother {
namespace xboard {

//状态事件生成器
class StatusEventProcess : public IProcessor {
 public:
  StatusEventProcess() {}
  ~StatusEventProcess() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

 private:
  FilterRule m_filterRule{};
  SpotValue m_mapLastValue{};
  std::string m_eventID{""};
};

}  // namespace xboard
}  // namespace xbrother
