#include "modbus_spots_commands_builder.h"

#include "../pkg/spot_build.h"

using namespace std;

bool ModbusSpotsCommands::parseCommand(
    const std::vector<std::vector<std::string>> &cmd,
    std::list<std::shared_ptr<Command>> commands) {
  for (unsigned int i = 0; i < cmd.size(); i++) {
    if (cmd[i].size() < 3) {
      continue;
    }
    if (cmd[i][0].empty() || cmd[i][1].empty()) {
      continue;
    }

    std::shared_ptr<Command> cmd = make_shared<Command>();

    cmd->command_type_ = ReadCommand;

    // TODO 生成组包收包信息

    commands.push_back(cmd);
  }
  return true;
}

int ModbusSpotsCommands::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  board->read_commands_;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令Errorf("%s
  // load template done", resource_id.c_str());
  if (templateinfo->baseInfo_.find("retry_times") !=
      templateinfo->baseInfo_.end()) {
    board->retry_times_ =
        atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & 0x7F;
  }

  // 包括长度计算和便宜，以及组包解包方式

  // 1,手动分组信息
  parseCommand(templateinfo->command_, board->read_commands_);

  // 2,读取测点并分组命令,校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
  }

  // 2,写测点并生成对应命令,校验测点合法性
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
  }
  return 0;
}

bool ModbusSpotsCommands::validateSpotInfo(Spot &spot) {
  if (spot.id < 1) {
    return false;
  }
  if (!spot.isDisplay) {
    return false;
  }
  // if (spot.GetValue(label::Label_FunctionCode).empty()) {
  //   Errorf("validateSpotInfo fail: function code empty");
  //   return false;
  // }
  return true;
}