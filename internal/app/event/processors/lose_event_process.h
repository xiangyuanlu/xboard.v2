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
  LostEventProcess() {
    m_lastValue.status = XbrotherStatus::Normal;
  }
  ~LostEventProcess() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; }
  //处理
  int Process(const SpotValue& spot) override;

 private:
  SpotValue m_lastValue{};
  std::string m_eventID{""};
  bool m_alarm{false};
  std::string m_curNum{};
};

}  // namespace xboard
}  // namespace xbrother
