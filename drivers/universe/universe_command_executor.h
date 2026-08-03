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
  void ResetRuntime();

  std::unique_ptr<RuntimeLua> runtime;

  CommandStatus WaitPrevCmd(Board& board);      //把上次采集命令未完成的延时做完，这个等待也是可能被控制指令打断
  int WaitThisCmd(Board& board, Command& cmd);  //把本次的采集命令延时做完，这个等待可能被控制指令打断

  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  std::mutex mtxWaits_;
  std::queue<int> waitQ_;
  std::unique_ptr<PeriodCommandHandler> periodCommandHandler_;
  std::string luafile_;
};
