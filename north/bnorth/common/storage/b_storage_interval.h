#pragma once

#include <shared_mutex>

#include "b_storage.h"
namespace xbrother {
namespace xboard {

//按时间间隔存储
class BStorageByInterval : public IBStorage {
 public:
  BStorageByInterval();
  ~BStorageByInterval();

  //初始化
  int Init() override;
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //存储
  int Storage(const SpotValue& spot) override;

 private:
  float m_interval{0.f};
  std::chrono::system_clock::time_point m_lastTime;
  std::string m_path;
};
}  // namespace xboard
}  // namespace xbrother