#pragma once
#include <command.h>

class LocalOSCommand : public Command {
 public:
  //手动构建的命令
  LocalOSCommand(CommandType mode);
  bool TryPushSpot(std::shared_ptr<Spot> spot);

  std::shared_ptr<ICommand> Clone(
      std::variant<int64_t, double, std::string> &args) override;
};