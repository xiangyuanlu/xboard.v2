#pragma once
#include <command.h>

#include <string>
#include <unordered_map>

class VirtualCommand : public Command {
  friend class VirtualCommandExecutor;

 public:
  //手动构建的命令
  VirtualCommand(CommandType mode, int maxSpot, float lower, float upper);
  bool TryPushSpot(std::shared_ptr<Spot> spot, std::string& args);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string>& args) override;

 private:
  int maxSpot_ = 100;
  float upper_ = 100;
  float lower_ = 0;

  std::unordered_map<std::string, std::vector<std::string>> spotArgs_;
};