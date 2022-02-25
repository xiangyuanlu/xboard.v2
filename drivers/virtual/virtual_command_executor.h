#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>

class VirtualCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;
};