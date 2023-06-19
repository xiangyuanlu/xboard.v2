
#pragma once

#include "../b_storage_absolute.h"
#include "../b_storage_data_convert.h"
namespace xbrother {
namespace xboard {
//按绝对值存储
class CTCCStorageByAbsolute : public BStorageByAbsolute {
 public:
  CTCCStorageByAbsolute();
  ~CTCCStorageByAbsolute();

  // //初始化
  int Init(const std::string& type) override;

  //存储
  int Storage(const SpotValue& spot) override;

 protected:
  // StorageRule m_rule{};
  // SpotValue m_lastValue{};
  // std::string m_path{};
  // std::string m_date{};
};
}  // namespace xboard
}  // namespace xbrother