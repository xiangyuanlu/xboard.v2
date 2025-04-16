#pragma once

#include <base/transfer.h>
#include <command.h>

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
using xbrother::transfer::ITransfer;

class CommandLog;
class CommandExecutor {
  public:
  virtual int Exec(ICommand& cmd, ITransfer& transfer) = 0;
};

class PeriodCommandHandler {
  using CommandCallBackFunc = std::function<int(Command&, XbrotherStatus)>;
  public:
  PeriodCommandHandler();
  ~PeriodCommandHandler() = default;

  void RegisterCmdFunc(CommandCallBackFunc func);
  void AddPeriodCommand(Command& command);
  void ProcPeriodCommand(Command& command, XbrotherStatus sts);

  private:
  uint64_t GetTimestamp();

  private:
  std::function<int(Command&, XbrotherStatus)> cmdCallBack_ = nullptr;
  std::map<ICommand*, uint64_t> cmdTimestamp_;
  int repeatPushInterval_ = -1;
  std::mutex mtxOper_;
};

class PingpongCommandExecutor : public CommandExecutor {
  public:
  PingpongCommandExecutor();
  int Exec(ICommand& cmd, ITransfer& transfer) override;

  private:
  CommandStatus WaitPrevCmd(Board& board);  //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd, uint64_t collectTimeCost);  //把本次的采集命令延时做完，这个等待可能被控制指令打断

  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::chrono::steady_clock::time_point last_log_time_;
  bool isFisrt_;
};