#include "santak_command.h"

SantakCommand::SantakCommand(PacketMode mode) {
  request_ = std::make_shared<SantakRequestPacket>(mode);
  response_ = std::make_shared<SantakResponcePacket>();
}

bool SantakCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string cmdId) {
  auto req = std::dynamic_pointer_cast<SantakRequestPacket>(request_);

  if (req->cmdId_.empty()) {
    req->cmdId_ = std::move(cmdId);
    return true;
  }
  if (req->cmdId_ != cmdId) {
    return false;
  }

  return true;
}

std::shared_ptr<ICommand> SantakCommand::Clone(std::variant<int64_t, double, std::string> &args) { return nullptr; }