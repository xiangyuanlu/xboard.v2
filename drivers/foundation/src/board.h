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

  // TODO：写测点和读测点 resource_id 的归一化 ，不考虑这个会导致以后推测点的时候，同一个测点id，读写都会推上去一份
  // 所以不能简单的分为：读测点和写测点
  std::vector<std::shared_ptr<Spot>> write_spots_;

  //写测点去哪里了？？？？？
  std::shared_ptr<CalcEngine> calcExpr;
  std::shared_ptr<CalcEngine> calcLua;

  std::list<std::shared_ptr<Command>> read_commands_;
  std::list<std::shared_ptr<Command>> write_commands_;

  std::pair<int, std::string> AddTransFunc(const std::string& funcTxt);
  void CompileFunc();

  double GetSpotValue(int idx);
  int Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);
  bool Deleted = false;  //标识设备是否被删除，Worker检测到此标识，就退出此Board的采集
};
