
#include "universe_command.h"

#include <absl/strings/str_split.h>
UniverseCommand::UniverseCommand(std::string id, const std::string& param) : cmdID_(id) {
  args_ = absl::StrSplit(param, absl::ByAnyChar(";；="), absl::SkipEmpty());
}
UniverseCommand::~UniverseCommand() {}
const std::string& UniverseCommand::ID() const { return cmdID_; }

void UniverseCommand::AddFlow(const std::vector<std::string>& args) {
  if (args.size() < 4) {
    flows_.emplace_back(std::make_shared<UniverseFlow>(args_, args[1], args[2], ""));
  } else {
    flows_.emplace_back(std::make_shared<UniverseFlow>(args_, args[1], args[2], args[3]));
  }
}

const std::vector<std::shared_ptr<UniverseFlow>>& UniverseCommand::Flows() { return flows_; }

bool UniverseCommand::TryPushSpot(std::shared_ptr<Spot> spot, const std::string& cmdId, int offset, int size) {
  if (cmdId != cmdID_) return false;

  std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

  parser->RecaculateParam(offset * 8, size);

  spots_.push_back(spot);
}

std::shared_ptr<ICommand> UniverseCommand::Clone(std::variant<int64_t, double, std::string>& args) { return nullptr; }