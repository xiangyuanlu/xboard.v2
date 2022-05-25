#pragma once

#include "pkg/boarddef/platform.h"

namespace xbrother {
namespace xboard {
class testClass {
 public:
  testClass();
  ~testClass();
  void Init(ISouthPlatform *pl, std::string pluginPath);

  void testRun1();
  void testRun2();

 private:
  ISouthPlatform *pl_;
  std::string pluginPath_;
};

}  // namespace xboard
}  // namespace xbrother