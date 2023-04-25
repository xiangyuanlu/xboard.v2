

#include "assets_command.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <board.h>

#include <iostream>
#include <memory>

#include "assets_packet.h"

AssetsCommand::AssetsCommand(CommandType mode, const std::string& cmdName, int addr, int code, int regBegin, int regNum) : manual_(true), cmdName_(cmdName) {
  command_type_ = mode;
  request_ = std::make_shared<AssetsRequestPacket>(mode, cmdName, addr, code, regBegin, regNum);
  response_ = std::make_shared<AssetsResponsePacket>(cmdName, addr, code, regBegin, regNum);

  if (cmdName_ == "$U-Detect") {
    detectedCmd_ = true;
  } else if (absl::StartsWith(cmdName_, "$U")) {
    std::vector<std::string_view> args = absl::StrSplit(cmdName_, absl::ByAnyChar("[-]"), absl::SkipEmpty());

    absl::SimpleAtoi(args[1], &uBeginIdx_);
    absl::SimpleAtoi(args[2], &uEndIdx_);

  } else if (absl::StartsWith(cmdName_, "$T")) {
    absl::SimpleAtoi(cmdName_.c_str() + 2, &period_);
  }
}

int AssetsCommand::DO(int sts) {
  if (detectedCmd_) {
    if (sts == 0) {
      execNum_++;

      uint8_t* resp = response_->buf.data();

      uint64_t uStsAll = 0;
      int size = resp[2];
      if (size > 8) {
        size = 8;
      }
      for (int i = 0; i < size; i++) {
        uStsAll = (uint64_t(resp[3 + i]) << (i * 8)) | uStsAll;
      }

      std::shared_ptr<Board> board = board_.lock();
      if (board != nullptr) {
        for (auto& icmd : board->read_commands_) {
          std::shared_ptr<AssetsCommand> cmd = std::dynamic_pointer_cast<AssetsCommand>(icmd);
          if (cmd->uBeginIdx_ > 0) {
            uint64_t uSts = uStsAll >> (cmd->uBeginIdx_ - 1) & ((1ull << (cmd->uEndIdx_ - cmd->uBeginIdx_ + 1)) - 1);
            if (uSts) {  //状态有变化
              cmd->skiped = false;
            }
          }
          if (cmd->period_ > 0) {
            if ((execNum_ % cmd->period_) == 0) {
              cmd->skiped = false;  //要执行一下周期检测
            }
          }
        }
      }
    } else if (sts & 0x0100) {  //命令执行超限
      std::shared_ptr<Board> board = board_.lock();
      if (board != nullptr) {
        for (auto& icmd : board->read_commands_) {
          std::shared_ptr<AssetsCommand> cmd = std::dynamic_pointer_cast<AssetsCommand>(icmd);
          cmd->skiped = false;  //所有命令重新执行
        }
      }
    }

  } else {
    if (sts == 0) skiped = true;  //非U位变化检测命令只成功执行一遍
  }

  return 0;
}

AssetsCommand::AssetsCommand(const std::string& protocol, int maxReg, int addr, int code) : maxReg_(maxReg), manual_(false) {
  command_type_ = CommandType::ReadCommand;
  request_ = std::make_shared<AssetsRequestPacket>(CommandType::ReadCommand, protocol, addr, code, 0, 0);
  response_ = std::make_shared<AssetsResponsePacket>(protocol, addr, code, 0, 0);
}

//动态构建一个写命令
std::shared_ptr<ICommand> AssetsCommand::Clone(std::variant<int64_t, double, std::string>& val) {
  //请求包
  auto req = std::dynamic_pointer_cast<AssetsRequestPacket>(request_);
  auto resp = std::dynamic_pointer_cast<AssetsResponsePacket>(response_);
  std::shared_ptr<AssetsCommand> cmd =
      std::make_shared<AssetsCommand>(CommandType::WriteCommand, req->protocol_, req->addr_, req->code_, req->regBegin_, req->regNum_);
  //生成要写入的参数

  cmd->board_ = this->board_;
  int bitNum = resp->GetRegisterBitNum() * req->regNum_;
  int byteNum = (bitNum + 7) / 8;

  if (byteNum < 2) {
    byteNum = 2;
  }
  std::string args(byteNum, 0);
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

    if (spots_[0]->spot_parser_->Parse((uint8_t*)args.data(), byteNum, val)) {
      auto reqNew = std::dynamic_pointer_cast<AssetsRequestPacket>(cmd->request_);
      reqNew->SetULen(uLen_);
      reqNew->args = std::move(args);
      return cmd;
    }
  }
  return nullptr;
}
bool AssetsCommand::TryPushSpot(std::shared_ptr<Spot> spot, uint code, uint regBegin, uint regEnd) {
  if (manual_) {
    auto req = std::dynamic_pointer_cast<AssetsRequestPacket>(request_);

    if ((req->code_ != code) || (regBegin < req->regBegin_) || (regEnd > (req->regNum_ + req->regBegin_ - 1))) return false;

    //计算偏移量
    auto resp = std::dynamic_pointer_cast<AssetsResponsePacket>(response_);
    int bitOffset = resp->GetRegisterBitOffset(regBegin);

    int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;

    std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

    parser->RecaculateParam(bitOffset, byteSize);

    spots_.push_back(spot);

    return true;
  } else {
    if (spots_.size() >= maxReg_) return false;
    auto req = std::dynamic_pointer_cast<AssetsRequestPacket>(request_);
    auto resp = std::dynamic_pointer_cast<AssetsResponsePacket>(response_);

    if (resp->Merge(regBegin, regEnd)) {
      req->Merge(regBegin, regEnd);
      //计算偏移量
      int bitOffset = resp->GetRegisterBitOffset(regBegin);
      int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;

      std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

      parser->RecaculateParam(bitOffset, byteSize);

      spots_.push_back(spot);
      return true;
    }
    return false;
  }
}
int AssetsCommand::SetULen(int uLen) {
  uLen_ = uLen;
  return 0;
}