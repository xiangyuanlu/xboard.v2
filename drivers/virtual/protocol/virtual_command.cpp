#include "virtual_command.h"

#include <absl/strings/str_split.h>

VirtualCommand::VirtualCommand(CommandType mode, int maxSpot) : maxSpot_(maxSpot) { command_type_ = mode; }

bool VirtualCommand::TryPushSpot(std::shared_ptr<virtual_spot> spot, float lower, float upper) {
  if (spots_.size() > maxSpot_) return false;
  spot->upper = upper;
  spot->lower = lower;
  spots_.push_back(spot);
  return true;
}

std::shared_ptr<ICommand> VirtualCommand::Clone(std::variant<int64_t, double, std::string>& args) { return nullptr; }