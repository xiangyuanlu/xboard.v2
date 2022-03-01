

#pragma once

#include <command.h>
#include <spot_value.h>
class BoardState {
 public:
  BoardState();
  BoardState(const std::string& params);
  XbrotherStatus Value();
  void SetCommandState(Command& cmd);

 private:
  XbrotherStatus xSts_{XbrotherStatus::UnKown};
};