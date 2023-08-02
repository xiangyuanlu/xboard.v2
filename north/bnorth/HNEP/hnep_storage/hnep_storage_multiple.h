
#pragma once

#include "storage/b_storage_multiple.h"
namespace xbrother {
namespace xboard {
//按绝对值存储
class HNEPStorageByMultiple : public BStorageByMultiple {
 public:
  HNEPStorageByMultiple();
  ~HNEPStorageByMultiple();

  // //初始化
  int Init(const std::string& type) override;

  //存储
  int Storage(const SpotValue& spot) override;
};
}  // namespace xboard
}  // namespace xbrother