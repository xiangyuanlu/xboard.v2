#include "lecs_command.h"

LecsCommand::LecsCommand(CommandType mode, int addr, int version, int cid1, int cid2, int size, std::string cmdInfo) {
  request_ = std::make_shared<LecsRequestPacket>(mode, addr, version, cid1, cid2, size, cmdInfo);
  response_ = std::make_shared<LecsResponcePacket>();
}

bool LecsCommand::TryPushSpot(std::shared_ptr<Spot> spot, int cid1, int cid2, std::string cmdInfo, int offset,
                              int length) {
  auto req = std::dynamic_pointer_cast<LecsRequestPacket>(request_);
  int cid1_ = req->cid1_;
  int cid2_ = req->cid2_;
  std::string cmdInfo_ = req->cmdInfo_;
  if (cid1_ == 0) {
    req->cid1_ = cid1;
    req->cid2_ = cid2;
    req->cmdInfo_ = cmdInfo;
    totalLen_ = length;
    return true;
  }

  if ((cid1_ != cid1) || (cid2_ != cid2) || cmdInfo_ != cmdInfo) return false;

  // TODO:计算测点的偏移量
  spots_.push_back(spot);

  totalLen_ += length;
}

std::shared_ptr<ICommand> LecsCommand::Clone(std::variant<int64_t, double, std::string> &args) { return nullptr; }