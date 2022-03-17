#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>

#include <mutex>
#include <queue>

using xbrother::transfer::ITransfer;

class SnmpPingpongCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;

 private:
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
};