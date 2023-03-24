#pragma once
#include "b_handler.h"

namespace xbrother {
namespace xboard {
class HunanEPHandler : public BHandler {
 public:
  HunanEPHandler();
  ~HunanEPHandler();

  bool Init() override;

 private:
};
}  // namespace xboard
}  // namespace xbrother
