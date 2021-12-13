#include "modbus_spots_commands_builder.h"

#include "../pkg/spot_build.h"
#include "./protocol/modbus_rtu_packet.h"

using namespace std;

//解析命令sheet页数据
bool ModbusSpotsCommands::parseCommand(
    int addr, std::string protocol,
    const std::vector<std::vector<std::string>> &cmd,
    std::list<std::shared_ptr<Command>> &commands) {
  for (unsigned int i = 0; i < cmd.size(); i++) {
    // check data format
    if (cmd[i].size() < 3) {
      continue;
    }
    if (cmd[i][0].empty() || cmd[i][1].empty()) {
      continue;
    }

    std::shared_ptr<Command> cmd = make_shared<Command>();
    cmd->id_ = i;
    cmd->command_type_ = ReadCommand;

    if (protocol == "modbusRTU") {
      auto req = make_shared<ModbusRtuReadSendPacket>();
      req->start_reg = atoi(cmd[i][1].c_str());
      req->len = abs(atoi(cmd[i][2].c_str()) - atoi(cmd[i][1].c_str()));
      req->addr = addr;
      req->code = atoi(cmd[i][0].c_str());

      cmd->request_ = req;
    } else if (protocol == "modbusTCP") {
      /* code */
    }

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
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令
  if (templateinfo->baseInfo_.find("retry_times") !=
      templateinfo->baseInfo_.end()) {
    board->retry_times_ =
        atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & 0x7F;
  }

  // check protocol
  if (board->board_info_->protocol == "") {
    if (templateinfo->baseInfo_.find("protocol") ==
        templateinfo->baseInfo_.end()) {
      return -1;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }

  string p = board->board_info_->protocol_param;
  int addr = 1;  // 根据protocol_param 分割出addr
  // 1,手动分组信息
  parseCommand(addr, board->board_info_->protocol, templateinfo->command_,
               board->read_commands_);

  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = make_shared<Spot>();
    spot->name = "";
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