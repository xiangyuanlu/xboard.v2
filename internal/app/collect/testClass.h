#pragma once

#include "pkg/boarddef/platform.h"

namespace xbrother {
namespace xboard {
class testClass {
 public:
  testClass();
  ~testClass();
  void Init(ISouthPlatform *pl, std::string pluginPath);

  void testRun(int i);

 private:
  ISouthPlatform *pl_;
  std::string pluginPath_;
};

}  // namespace xboard
}  // namespace xbrother