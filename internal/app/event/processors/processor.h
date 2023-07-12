#pragma once

#include <string>

#include "pkg/boarddef/spot_value.h"
namespace xbrother {
namespace xboard {

class IProcessor {
 public:
  IProcessor() {}
  virtual ~IProcessor() {}

  //初始化
  virtual int Init() = 0;
  //反初始化
  virtual int Unmarshal(const std::string& rule) = 0;
  //处理
  virtual int Process(const SpotValue& spot) = 0;
  //终止
  virtual int Stop() = 0;
};
}  // namespace xboard
}  // namespace xbrother
