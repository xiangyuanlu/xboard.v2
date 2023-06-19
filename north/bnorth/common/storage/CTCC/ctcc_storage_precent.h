
#pragma once
#include "../b_storage_data_convert.h"
#include "../b_storage_precent.h"
namespace xbrother {
namespace xboard {

//按百分比存储
class CTCCStorageByPrecent : public BStorageByPrecent {
 public:
  CTCCStorageByPrecent();
  ~CTCCStorageByPrecent();

  // //初始化
  int Init(const std::string& type) override;

  //存储
  int Storage(const SpotValue& spot) override;
};
}  // namespace xboard
}  // namespace xbrother