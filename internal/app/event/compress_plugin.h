#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"

namespace xbrother {
namespace xboard {

class CompressPlugin : public IProcessor {
 public:
  CompressPlugin();
  ~CompressPlugin();

  //初始化
  int Init() override;
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

  void SetRule(const CompressRule& rule);

 private:
  CompressRule m_compressRule{};
  SpotValue m_lastVaule{};
  std::chrono::system_clock::time_point m_lastTime;
};

}  // namespace xboard
}  // namespace xbrother
