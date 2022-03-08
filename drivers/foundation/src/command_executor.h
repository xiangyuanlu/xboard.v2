#pragma once

#include <base/transfer.h>
#include <command.h>

#include <mutex>
#include <queue>
using xbrother::transfer::ITransfer;

class CommandLog;
class CommandExecutor {
 public:
  virtual int Exec(ICommand& cmd, ITransfer& transfer) = 0;
};

class PingpongCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;

 private:
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* log);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
};