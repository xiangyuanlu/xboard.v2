#pragma once
#include <iostream>
#include <map>

#include "internal/app/event/processor.h"

namespace xbrother {
namespace xboard {
class IProcessor;
template <typename ProcessortImpl>
class ProcessorFactory {
 public:
  ProcessorFactory() {}
  ~ProcessorFactory() {}
  static IProcessor *CreateProcess() { return new ProcessortImpl(); }
};

}  // namespace xboard
}  // namespace xbrother
