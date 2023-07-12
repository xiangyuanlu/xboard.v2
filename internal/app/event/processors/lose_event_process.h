#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processors/processor.h"

namespace xbrother {
namespace xboard {
//丢失事件生成器
class LostEventProcess : public IProcessor {
 public:
  LostEventProcess() { m_lastValue.status = XbrotherStatus::Normal; }
  ~LostEventProcess() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; }
  //处理
  int Process(const SpotValue& spot) override;

  int Stop() override { return 0; }

 private:
  SpotValue m_lastValue{};
  bool m_alarm{false};
  EventInfo m_bornEventInfo;  //事件产生时记录
};

}  // namespace xboard
}  // namespace xbrother
