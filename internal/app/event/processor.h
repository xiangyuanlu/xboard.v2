#pragma once

#include <string>

#include "internal/app/event/event_app.h"
#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/register.h"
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
  virtual int Unmarshal(std::string& name) = 0;
  //处理
  virtual int Process(const SpotValue& spot, const Rules& rules) = 0;
};

class FilterAndCompress : public IProcessor {
 public:
  FilterAndCompress() {}
  virtual ~FilterAndCompress() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override {
    IProcessor* filter =
        ProcessorFactory<IProcessor>::Instance().GetProcessor(FILTER);
    IProcessor* compress =
        ProcessorFactory<IProcessor>::Instance().GetProcessor(COMPRESS);
    if (!filter->Process(spot, rules)) return 0;
    if (!compress->Process(spot, rules)) return 0;
    return 0;
  }
};

class OnlyFilter : public IProcessor {
 public:
  OnlyFilter() {}
  virtual ~OnlyFilter() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override {
    IProcessor* filter =
        ProcessorFactory<IProcessor>::Instance().GetProcessor(FILTER);
    if (!filter->Process(spot, rules)) return 0;
    return 0;
  }
};

class Onlyompress : public IProcessor {
 public:
  Onlyompress() {}
  virtual ~Onlyompress() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override {
    IProcessor* compress =
        ProcessorFactory<IProcessor>::Instance().GetProcessor(COMPRESS);
    if (!compress->Process(spot, rules)) return 0;
    return 0;
  }
};

}  // namespace xboard
}  // namespace xbrother
