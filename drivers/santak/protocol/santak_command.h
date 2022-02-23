#pragma once
#include <command.h>

#include <string>

#include "santak_packet.h"
class SantakCommand : public Command {
 public:
  //手动构建的命令
  SantakCommand(PacketMode mode);
  bool TryPushSpot(std::shared_ptr<Spot> spot, std::string arg);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

 private:
};