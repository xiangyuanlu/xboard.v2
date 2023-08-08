#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processors/processor.h"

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

  int Stop() override { return 0; }

 private:
  FilterRule m_filterRule{};
  SpotValue m_mapLastValue{};
  EventInfo m_bornEventInfo;  //事件产生时记录
};

}  // namespace xboard
}  // namespace xbrother
