#pragma once

#include <list>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "board_info.h"
#include "calc/calc_engine.h"
#include "command.h"
#include "error_code.h"
using drivers::foundation::cal::CalcEngine;
class Board {
  public:
  std::shared_ptr<BoardInfo> board_info_;
  bool is_capture_packet_;
  uint8_t retry_times_;  // 重试次数

  ///注意：！！！！！
  ///点表中的测点ID必须严格按照从1开始，并满足+1递增，否则在计算测点转换函数的的时候会计算错误
  std::vector<std::shared_ptr<Spot>> read_spots_;

  std::shared_ptr<CalcEngine> calcExpr;
  std::shared_ptr<CalcEngine> calcLua;

  std::vector<std::shared_ptr<Spot>> write_spots_;
  std::list<std::shared_ptr<Command>> read_commands_;
  std::list<std::shared_ptr<Command>> write_commands_;

  std::pair<int, std::string> AddTransFunc(const std::string& funcTxt);
  void CompileFunc();

  double GetSpotValue(int idx);
};
