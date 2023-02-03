#include "iec104_command.h"

#include "absl/strings/numbers.h"
#include "absl/strings/string_view.h"

Iec104Command::Iec104Command(CommandType mode) { command_type_ = mode; }

bool Iec104Command::TryPushSpot(std::shared_ptr<Spot> spot) {
  spots_.push_back(spot);

  return true;
}

std::shared_ptr<ICommand> Iec104Command::Clone(
    std::variant<int64_t, double, std::string>& val) {
  std::shared_ptr<Iec104Command> cmd =
      std::make_shared<Iec104Command>(command_type_);
  //生成要写入的参数

  cmd->board_ = this->board_;

  return cmd;
}