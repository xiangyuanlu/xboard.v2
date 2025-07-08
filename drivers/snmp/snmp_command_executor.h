#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>
#include <atomic>

#include <chrono>
#include <mutex>
#include <queue>

using xbrother::transfer::ITransfer;

class SnmpPingpongCommandExecutor : public CommandExecutor {
  public:
  SnmpPingpongCommandExecutor();
  ~SnmpPingpongCommandExecutor () {
    if (push_trap_value_thread_.joinable()) {
      isPushingTrapVale.store(false);
      push_trap_value_thread_.join();
    }
  }
  int Exec(ICommand& cmd, ITransfer& transfer) override;

  private:
  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus WaitPrevCmd(Board& board);      //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd);  //把本次的采集命令延时做完，这个等待可能被控制指令打断
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::chrono::steady_clock::time_point last_log_time_;
  bool isFisrt_;
  std::thread push_trap_value_thread_;  
  std::vector<SpotValue> board_value_cache_
  std::mutex board_value_mutex_;
  void PushTrapValue(const std::vector<SpotValue>& list);
  void PopTrapValue(std::vector<SpotValue>& list);
  void SetTrapBoard(const SpotValue& brd);
  void GetTrapBoard(SpotValue& brd);
  std::atomic<bool> isPushingTrapVale; 
  std::atomic<bool> isReg_;
  SpotValue board_vale_trap_;
};