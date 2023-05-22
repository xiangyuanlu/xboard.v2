#include "lecs_command.h"

#include <absl/strings/numbers.h>
LecsCommand::LecsCommand(CommandType mode, int addr, int version, int cid1, int cid2, int size, std::string cmdInfo) {
  command_type_ = mode;
  request_ = std::make_shared<LecsRequestPacket>(mode, addr, version, cid1, cid2, size, cmdInfo);
  response_ = std::make_shared<LecsResponsePacket>(addr, version);
}

bool LecsCommand::TryPushSpot(std::shared_ptr<Spot> spot, int cid1, int cid2, std::string cmdInfo, int offset, int length) {
  auto req = std::dynamic_pointer_cast<LecsRequestPacket>(request_);
  auto resp = std::dynamic_pointer_cast<LecsResponsePacket>(response_);
  // sesp->totalLen;
  //每加一个命令增加总长

  int cid1_ = req->cid1_;
  int cid2_ = req->cid2_;
  std::string cmdInfo_ = req->cmdInfo_;
  if (cid1_ == 0) {
    req->cid1_ = cid1;
    req->cid2_ = cid2;
    req->cmdInfo_ = cmdInfo;
  }

  if ((req->cid1_ != cid1) || (req->cid2_ != cid2) || req->cmdInfo_ != cmdInfo) return false;
  int bitOffset = 0;
  std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);
  // TODO:计算测点的偏移量
  if (offset < 0) {
    if (length == 0) {
      bitOffset = (totalLen_ - lastLen_) * 8;
    } else {
      bitOffset = totalLen_ * 8;
      totalLen_ += length;
      lastLen_ = length;
      resp->totalLen += length;
    }

  } else {
    bitOffset = 13 * 8 + offset * 8;
    lastLen_ = length;
  }
  parser->RecaculateParam(bitOffset, lastLen_);

  spots_.push_back(spot);

  return true;
}

std::shared_ptr<ICommand> LecsCommand::Clone(std::variant<int64_t, double, std::string>& val) {
  auto req = std::dynamic_pointer_cast<LecsRequestPacket>(request_);
  auto resp = std::dynamic_pointer_cast<LecsResponsePacket>(response_);
  std::shared_ptr<LecsCommand> cmd =
      std::make_shared<LecsCommand>(CommandType::WriteCommand, req->addr_, req->ver_, req->cid1_, req->cid2_, req->size_, req->cmdInfo_);
  //生成要写入的参数

  cmd->board_ = this->board_;

  std::string args(req->size_, 0);
  if (spots_.size() > 0) {
    Spot& spot = *spots_[0];

    if (val.index() == 2) {
      std::string inTxt = std::get<2>(val);
      if (auto kv = spot.stsMapper_.find(inTxt); kv != spot.stsMapper_.end()) {
        val = (int64_t)(kv->second);
      } else if (spot.value_type < XbrotherValueType::VString) {
        double inVal;
        if (absl::SimpleAtod(inTxt, &inVal) == false) {
          return nullptr;
        }
        val = inVal;
      }
    }

    if (spots_[0]->spot_parser_->Parse((uint8_t*)args.data(), req->size_, val)) {
      auto reqNew = std::dynamic_pointer_cast<LecsRequestPacket>(cmd->request_);
      reqNew->args = std::move(args);
      return cmd;
    }
  }
  return nullptr;
}