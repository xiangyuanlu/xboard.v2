#pragma once

#include <base/transfer.h>
#include <command.h>

using xbrother::transfer::ITransfer;

class CommandExecutor {
 public:
  virtual int Exec(ICommand& cmd, ITransfer& transfer) = 0;
};

class PingpongCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;
};