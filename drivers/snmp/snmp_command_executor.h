#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>

using xbrother::transfer::ITransfer;

class SnmpPingpongCommandExecutor : public CommandExecutor {
  public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;
};