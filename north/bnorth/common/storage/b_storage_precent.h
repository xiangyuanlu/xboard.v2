
#pragma once
#include "b_storage_abstract.h"
#include "b_storage_data_convert.h"
namespace xbrother {
namespace xboard {

//按百分比存储
class BStorageByPrecent : public BStorageByAbstract {
 public:
  BStorageByPrecent();
  ~BStorageByPrecent();

  //存储
  int Storage(const SpotValue& spot) override;

 protected:
  // StorageRule m_rule{};
  // SpotValue m_lastValue{};
  // std::string m_path{};
};
}  // namespace xboard
}  // namespace xbrother