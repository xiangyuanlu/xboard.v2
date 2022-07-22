#pragma once
#include <command.h>

#include <string>

#include "lecs_packet.h"
class LecsCommand : public Command {
  public:
  //手动构建的命令
  LecsCommand(CommandType mode, int addr, int version, int cid1, int cid2, int size, std::string cmdInfo);
  bool TryPushSpot(std::shared_ptr<Spot> spot, int cid1, int cid2, std::string cmdInfo, int offset, int length);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

  private:
  int totalLen_ = 13;
  int lastLen_ = 0;
};