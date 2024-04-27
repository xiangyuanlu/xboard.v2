#pragma once
#include <command.h>

#include <string>

#include "santak_packet.h"
class SantakCommand : public Command {
  public:
  //手动构建的命令
   SantakCommand(CommandType mode, const std::string& cmdId,
                 const std::string& cmdTpl, const std::string& rspHead,
                 const std::string& body, const std::string& rspTail);
   bool TryPushSpot(std::shared_ptr<Spot> spot, std::string arg, int spotId);

   std::shared_ptr<ICommand> Clone(
       std::variant<int64_t, double, std::string>& args) override;

  private:
  //   int offset_ = 0;
  std::string cmdId_;
  std::string cmdTpl_;
};