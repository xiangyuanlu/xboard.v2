
#pragma once
#include "storage/b_storage_precent.h"
namespace xbrother {
namespace xboard {

//按百分比存储
class HNEPStorageByPrecent : public BStorageByPrecent {
 public:
  HNEPStorageByPrecent();
  ~HNEPStorageByPrecent();

  // //初始化
  int Init(const std::string& type) override;

  //存储
  int Storage(const SpotValue& spot) override;
};
}  // namespace xboard
}  // namespace xbrother