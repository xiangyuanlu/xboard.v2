
#pragma once

#include "b_storage_abstract.h"
#include "b_storage_data_convert.h"
namespace xbrother {
namespace xboard {
//按绝对值存储
class BStorageByMultiple : public BStorageByAbstract {
 public:
  BStorageByMultiple();
  ~BStorageByMultiple();

  //存储
  int Storage(const SpotValue& spot) override;
};
}  // namespace xboard
}  // namespace xbrother