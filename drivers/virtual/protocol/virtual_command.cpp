#include "virtual_command.h"

#include <absl/strings/str_split.h>
#include <board.h>
VirtualCommand::VirtualCommand(CommandType mode, int maxSpot) : maxSpot_(maxSpot) { command_type_ = mode; }

bool VirtualCommand::TryPushSpot(std::shared_ptr<virtual_spot> spot, float lower, float upper) {
  if (spots_.size() > maxSpot_) return false;
  spot->upper = upper;
  spot->lower = lower;
  spots_.push_back(spot);
  return true;
}

std::shared_ptr<ICommand> VirtualCommand::Clone(std::variant<int64_t, double, std::string>& args) {
  std::shared_ptr<VirtualCommand> cmd = std::make_shared<VirtualCommand>(CommandType::WriteCommand, 1);
  cmd->board_ = this->board_;
  auto brd = this->board_.lock();
  bool is_found = false;
  for (auto& c : brd->read_commands_) {
    VirtualCommand& command = dynamic_cast<VirtualCommand&>(*c);
    for (auto& spot : command.spots_) {
      if (spot->resource_id == spots_[0]->resource_id) {
        spot->lastValue_ = args;
        is_found = true;
        break;
      }
    }
    if (is_found) break;
  }

  return cmd;
}