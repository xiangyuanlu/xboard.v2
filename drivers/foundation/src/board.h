#pragma once

#include <list>
#include <mutex>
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

  //根据索引排序的测点
  std::unordered_map<int, std::shared_ptr<Spot>> spotByIdx_;
  //写测点对应的命名
  std::unordered_map<std::string, std::shared_ptr<ICommand>> cmdById_;

  std::shared_ptr<CalcEngine> calcExpr;
  std::shared_ptr<CalcEngine> calcLua;

  std::list<std::shared_ptr<ICommand>> read_commands_;

  std::mutex mtxWrCmd_;
  //每个线程完成一次采集后，去检查write_commands_，有没有新的控制指令去执行
  std::list<std::shared_ptr<ICommand>> write_commands_;
  std::pair<int, std::string> AddTransFunc(const std::string& funcTxt);
  void CompileFunc();

  double GetSpotValue(int idx);
  int Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);
  bool Deleted = false;  //标识设备是否被删除，Worker检测到此标识，就退出此Board的采集
};
