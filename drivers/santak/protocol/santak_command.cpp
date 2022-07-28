#include "santak_command.h"

#include <absl/strings/str_split.h>
SantakCommand::SantakCommand(CommandType mode, const std::string& cmdId, const std::string& cmdTpl) : cmdId_(cmdId), cmdTpl_(cmdTpl) {
  command_type_ = mode;
  request_ = std::make_shared<SantakRequestPacket>(mode, cmdId);
  response_ = std::make_shared<SantakResponcePacket>();
  //确定测点数量和buff长度
  bitSpotCount = std::count(cmdTpl.begin(), cmdTpl.end(), 'b');
}

bool SantakCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string cmdId) {
  if (cmdId_ != cmdId) {
    return false;
  }

  int length = cmdTpl_.size();

  for (int i = offset_; i < length; i++) {
    if (std::isalpha(cmdTpl_[i])) {
      break;
    }
    offset_ = i + 1;
  }

  //测点全部匹配了，不能再添加新的测点了
  if (offset_ >= length) {
    return false;
  }

  bool isBitSpot = false;
  int endIdx = offset_;
  for (int i = offset_; i < length; i++) {
    if (std::isblank(cmdTpl_[i]) || std::isdigit(cmdTpl_[i])) {
      break;
    }
    if (cmdTpl_[i] == 'b') {
      isBitSpot = true;
      endIdx = i + 1;
      break;
    }

    if (std::isalpha(cmdTpl_[i]) && (cmdTpl_[i] != cmdTpl_[offset_])) {
      break;
    }
    endIdx = i + 1;
  }

  int pkgOffset = 1;  //包头为'(' 一个字节长度
  for (int i = 0; i < offset_; i++) {
    if (std::isdigit(cmdTpl_[i])) continue;
    pkgOffset++;
  }
  std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);
  if (isBitSpot) {
    parser->RecaculateParam((1 + length - bitSpotCount) * 8, bitSpotCount);
  } else {
    parser->RecaculateParam(pkgOffset * 8, endIdx - offset_);
  }

  offset_ = endIdx;
  spots_.push_back(spot);
  return true;
}

std::shared_ptr<ICommand> SantakCommand::Clone(std::variant<int64_t, double, std::string>& args) { return nullptr; }