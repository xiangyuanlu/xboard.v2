#pragma once
#include <command.h>

#include <string>
#include <unordered_map>

class VirtualCommand : public Command {
  friend class VirtualCommandExecutor;

  public:
  //手动构建的命令
  VirtualCommand(CommandType mode, int maxSpot);
  bool TryPushSpot(std::shared_ptr<virtual_spot> spot, float lower, float upper);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string>& args) override;

  private:
  int maxSpot_ = 100;
};