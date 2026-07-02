#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>

#include <chrono>
#include <mutex>
#include <queue>

using xbrother::transfer::ITransfer;

class SnmpPingpongCommandExecutor : public CommandExecutor {
  public:
  SnmpPingpongCommandExecutor();
  int Exec(ICommand& cmd, ITransfer& transfer) override;

  private:
  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus WaitPrevCmd(Board& board);      //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd);  //把本次的采集命令延时做完，这个等待可能被控制指令打断
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::mutex mtxLog_;
  std::mutex mtxPeriod_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::chrono::steady_clock::time_point last_log_time_;
  bool isFisrt_;
};
