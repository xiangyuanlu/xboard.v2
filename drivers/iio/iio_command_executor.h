#pragma once

#include <base/transfer.h>
#include <command_executor.h>

class IIOCommandExecutor : public CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer) override;
};