#pragma once

#include <base/transfer.h>
#include <command.h>

#include <list>
#include <mutex>
#include <queue>
using xbrother::transfer::ITransfer;

class CommandLog;
class iec61850CommandExecutor {
 public:
  int Exec(ICommand& cmd, ITransfer& transfer);
  void readAll();

 private:
  std::list<std::shared_ptr<Board>> running_boards_;     //正在采集的board
  std::list<std::shared_ptr<Board>> connecting_boards_;  //正在重连的board

  int PushValue(Command& command, XbrotherStatus sts);
  CommandStatus Do(ICommand& cmd, ITransfer& transfer);
  // std::mutex mtxWaits_;
  // std::queue<int> waitQ_;
};