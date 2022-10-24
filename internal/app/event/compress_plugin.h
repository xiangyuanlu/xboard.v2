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
  int Unmarshal(std::string& name) override;
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;

 private:
  int Compress(const SpotValue& spot, const CompressRule& rule);

 private:
  std::unordered_map<std::string, SpotValue> m_mapLastVaule;
  std::unordered_map<std::string, std::chrono::system_clock::time_point>
      m_mapLastTime;
};

}  // namespace xboard
}  // namespace xbrother
