#pragma once

#include <list>
#include <mutex>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "abstract_agent.h"
#include "board_info.h"
#include "board_state.h"
#include "calc/calc_engine.h"
#include "command.h"
#include "command_log.h"
#include "error_code.h"
#include "package_capture.h"
using drivers::foundation::cal::CalcEngine;
class AbstractAgent;
class Board {
 public:
  std::shared_ptr<BoardInfo> board_info_;
  std::weak_ptr<AbstractAgent> agent_;
  bool is_capture_packet_;

  static constexpr int MaxTryNum = 0x7F;  //最大命令重试次数
  uint8_t retry_times_ = 1;               // 重试次数
  std::variant<int64_t, double, std::string> break_off_value_ = std::string("-");
  //根据索引排序的测点
  std::unordered_map<int, std::shared_ptr<Spot>> spotByIdx_;
  //写测点对应的命名
  std::unordered_map<std::string, std::shared_ptr<ICommand>> cmdById_;

  std::shared_ptr<CalcEngine> calcExpr;
  std::shared_ptr<CalcEngine> calcLua;

  PackageCapture capture_;

  std::vector<std::shared_ptr<ICommand>> read_commands_;

  BoardState status_;  //板卡状态

  std::mutex mtxWrCmd_;
  std::mutex mtxDebug_;

  uint64_t debugBeginTime_;
  std::list<std::shared_ptr<CommandLog>> debugLogs_;
  //每个线程完成一次采集后，去检查write_commands_，有没有新的控制指令去执行
  std::list<std::shared_ptr<ICommand>> write_commands_;
  std::vector<std::shared_ptr<ICommand>> soe_read_commands_;
  uint32_t send_collect_num_ = 0;
  int last_command_id_ = -1;
  int begin_command_id_ = -1;
  std::pair<int, std::string> AddTransFunc(const std::string& funcTxt, int id);
  void CompileFunc();

  virtual ~Board(){};

  /**
   * @brief 开启抓包
   *
   * @param json 格式
   * @return int
   */
  std::string StartTrace(const std::string& param);
  std::string StopTrace(const std::string& param);

  std::string TraceStatus();
  std::variant<int64_t, double, std::string> GetSpotValue(int idx);

  /**
   * @brief 设置要调试的命令
   *
   * @param 以","分割的命令
   * @return int
   */
  int SetDebug(const std::string& cmdsDebug);

  int GetDebugLog(const std::string& debugId, std::string& logs);
  int AddDebugLog(std::shared_ptr<CommandLog> log);

  /**
   * @brief 获取命令参数
   *
   * @param param json格式的命令
   * @return int 0成功
   */
  int GetCommands(std::string& param);
  /**
   * @brief 测试板卡连同性
   *
   * @return int 0 OK else failed
   */
  int TestConnect();
  int Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);
  bool Deleted = false;  //标识设备是否被删除，Worker检测到此标识，就退出此Board的采集

 public:
  //虚拟设备修改参数
  void SetStatu(const std::string& statu, std::string& result);
  void SetRange(const std::string& params, std::string& result);
  void GetRange(std::string& result);
  void ResetRange(const std::string& resouce_id, std::string& result);
  bool virtual_enable = true;
};
