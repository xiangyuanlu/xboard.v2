#pragma once

#include <base/transfer.h>
#include <command.h>
#include <command_executor.h>
#include <interp/runtime_lua.h>

#include <mutex>
#include <queue>
using xbrother::transfer::ITransfer;

class UniverseCommandExecutor : public CommandExecutor {
 public:
  UniverseCommandExecutor(const std::string& luaFile);
  int Exec(ICommand& cmd, ITransfer& transfer) override;

 private:
  RuntimeLua runtime;
  int PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
};