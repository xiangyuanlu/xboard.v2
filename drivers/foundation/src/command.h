#pragma once
#include <condition_variable>
#include <mutex>
#include <thread>
#include <variant>

#include "base/transfer.h"
#include "packet.h"
#include "spot.h"
enum CommandType { WriteCommand = 0, ReadCommand = 1 };

class ICommand {
 public:
  std::weak_ptr<Board> board_;
  ICommand(){};
  virtual ~ICommand(){};

  virtual std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) = 0;
};

class Command : public ICommand {
 public:
  uint32_t id_;
  CommandType command_type_;  // 命令类型

  std::shared_ptr<PacketBase> request_;

  std::shared_ptr<PacketBase> response_;

  uint32_t priority_;
  uint64_t last_collect_timestamp_;
  std::vector<std::shared_ptr<Spot>> spots_;

  bool skiped = false;   //忽略此命令的执行
  bool inDebug = false;  //此命令是否处于调试状态

  int Wait();

  int Notify(int sts);

 private:
  int cmdSts_ = -1;
  std::mutex mtxWait_;
  std::condition_variable condWait_;
};
