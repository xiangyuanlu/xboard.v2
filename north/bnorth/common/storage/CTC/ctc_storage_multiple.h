
#pragma once

#include "../b_storage_data_convert.h"
#include "../b_storage_multiple.h"
namespace xbrother {
namespace xboard {
//按绝对值存储
class CTCStorageByMultiple : public BStorageByMultiple {
 public:
  CTCStorageByMultiple();
  ~CTCStorageByMultiple();

  // //初始化
  int Init(const std::string& type) override;

  //存储
  int Storage(const SpotValue& spot) override;

  // int Check() override;

 private:
  StorageRule m_rule{};
  SpotValue m_lastValue{};
  std::string m_path{};
  std::string m_date{};
};
}  // namespace xboard
}  // namespace xbrother