
#pragma once
#include "b_storage.h"
namespace xbrother {
namespace xboard {

//按百分比存储
class BStorageByRelatuve : public IBStorage {
 public:
  BStorageByRelatuve();
  ~BStorageByRelatuve();

  //初始化
  int Init() override;
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //存储
  int Storage(const SpotValue& spot) override;

 private:
  float m_relatuveVal{0.f};
  SpotValue m_lastValue{};
  std::string m_path;
};
}  // namespace xboard
}  // namespace xbrother