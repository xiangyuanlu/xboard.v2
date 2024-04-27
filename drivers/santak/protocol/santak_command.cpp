#include "santak_command.h"

#include <absl/strings/str_split.h>
SantakCommand::SantakCommand(CommandType mode, const std::string& cmdId,
                             const std::string& cmdTpl,
                             const std::string& rspHead,
                             const std::string& body,
                             const std::string& rspTail)
    : cmdId_(cmdId), cmdTpl_(cmdTpl) {
  command_type_ = mode;
  request_ = std::make_shared<SantakRequestPacket>(mode, cmdId);
  response_ = std::make_shared<SantakResponcePacket>(rspHead, body, rspTail);
  //确定测点数量和buff长度
}

bool SantakCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string cmdId, int spotId) {
  if (cmdId_ != cmdId) {
    return false;
  }
  std::vector<std::string> cmds = absl::StrSplit(cmdTpl_, " ");
  if (spotId > cmds.size() || spotId <= 0) {
    return false;
  }
  //单条命令对应的字节数
  int length = cmds[spotId - 1].size();
  //包头一个字节
  int offset = 1;

  for (int i = 0; i < spotId - 1; i++) {
    offset += cmds[i].size();
    //加上空格的一个字节偏移
    ++offset;
  }
  std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);
  parser->RecaculateParam(offset * 8, length);

  spots_.push_back(spot);
  return true;
}

std::shared_ptr<ICommand> SantakCommand::Clone(std::variant<int64_t, double, std::string>& args) { return nullptr; }