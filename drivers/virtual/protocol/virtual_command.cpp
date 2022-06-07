#include "virtual_command.h"

#include <absl/strings/str_split.h>

VirtualCommand::VirtualCommand(CommandType mode, int maxSpot, float lower, float upper) : maxSpot_(maxSpot), lower_(lower), upper_(upper) {
  command_type_ = mode;
}

bool VirtualCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string& args) {
  if (spots_.size() > maxSpot_) return false;

  std::vector<std::string> argList = absl::StrSplit(args, absl::ByChar(','), absl::SkipEmpty());

  spotArgs_[spot->resource_id] = argList;

  spots_.push_back(spot);
  return true;
}

std::shared_ptr<ICommand> VirtualCommand::Clone(std::variant<int64_t, double, std::string>& args) { return nullptr; }