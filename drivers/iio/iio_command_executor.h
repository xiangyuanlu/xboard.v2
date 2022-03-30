#pragma once

#include <base/transfer.h>
#include <command_executor.h>

class IIOCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;

 private:
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* log);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
};