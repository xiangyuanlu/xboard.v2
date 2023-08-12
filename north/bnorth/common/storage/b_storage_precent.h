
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
};
}  // namespace xboard
}  // namespace xbrother