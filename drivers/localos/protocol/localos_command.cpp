#include "localos_command.h"

#include "absl/strings/numbers.h"
#include "absl/strings/string_view.h"

LocalOSCommand::LocalOSCommand(CommandType mode) { command_type_ = mode; }

bool LocalOSCommand::TryPushSpot(std::shared_ptr<Spot> spot) {
  spots_.push_back(spot);

  return true;
}

std::shared_ptr<ICommand> LocalOSCommand::Clone(
    std::variant<int64_t, double, std::string>& val) {
  std::shared_ptr<LocalOSCommand> cmd =
      std::make_shared<LocalOSCommand>(command_type_);
  //生成要写入的参数

  cmd->board_ = this->board_;

  return cmd;
}
