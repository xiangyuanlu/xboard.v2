#include "modbus_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <iostream>
#include <string_view>

#include "protocol/modbus_command.h"
#include "protocol/modbus_packet.h"
#include "spot_build.h"
#include "util/util.h"

using namespace std;
using namespace xbrother;

const int MAX_REGISTER_COUNT = 127;

int getCodeLen(int code, uint32_t begin_registry, uint32_t end_registry) {
  if (code == 0x03 || code == 0x04 || code == 0x10) {
    return (end_registry - begin_registry + 1) * 2;
  }
  if (code == 0x01 || code == 0x02 || code == 0x0F) {
    if ((end_registry - begin_registry + 1) % 8 == 0) {
      return (end_registry - begin_registry + 1) / 8;
    }
    return (end_registry - begin_registry + 1) / 8 + 1;
  }
  return 0;
}

int GetBitOffset(std::string &protocol, int code, uint32_t reg_package, uint32_t reg_spot) {
  int reg_size = 2;
  return 0;
}

int getExpectLen(string pro, int code, uint32_t begin_registry, uint32_t end_registry) {
  if (code == 0x01 || code == 0x02 || code == 0x03 || code == 0x04) {
    if (pro == "modbusRTU") {
      return 5 + getCodeLen(code, begin_registry, end_registry);
    }
    if (pro == "modbusRTU_HALF") {
      return 5 + (getCodeLen(code, begin_registry, end_registry) / 2);
    }
    if (pro == "modbusRTU_PDU") {
      return 6 + getCodeLen(code, begin_registry, end_registry);
    }
    if (pro == "modbusASCII") {
      return 11 + getCodeLen(code, begin_registry, end_registry) * 2;
    }
    if (pro == "modbusTCP") {
      return 9 + getCodeLen(code, begin_registry, end_registry);
    }
    return 5 + getCodeLen(code, begin_registry, end_registry);
  }
  return -1;
}

//解析命令sheet页数据
bool ModbusCommandBuilder::parseCommand(int addr, std::shared_ptr<Board> board,
                                        std::shared_ptr<BoardTemplate> boardTpl) {
  std::string protocol = board->board_info_->protocol;
  std::vector<std::shared_ptr<ICommand>> &commands = board->read_commands_;
  const std::vector<std::vector<std::string>> &cmds = boardTpl->command_;

  int cmdID = 0;
  for (const auto &cmdArgs : cmds) {
    if (cmdArgs.size() < 3) continue;  //手动命令列表至少有3列
    if (cmdArgs[0].empty() || cmdArgs[1].empty()) continue;

    int code = 0;

    if (absl::SimpleHexAtoi(cmdArgs[0], &code) == false) continue;

    int regBegin = 0;
    int regEnd = 0;

    auto var = absl::SimpleAtoi(cmdArgs[1], &regBegin);
    var = absl::SimpleAtoi(cmdArgs[2], &regEnd);

    if (regBegin > regEnd) {
      std::swap(regBegin, regEnd);
    }
    std::shared_ptr<ModbusCommand> cmdManual =
        make_shared<ModbusCommand>(ModbusMode::kModbusRead, protocol, addr, code, regBegin, regEnd - regBegin + 1);

    cmdManual->board_ = board;
    cmdManual->id_ = cmdID++;
    cmdManual->command_type_ = ReadCommand;

    commands.push_back(cmdManual);
  }

  return true;
}

bool ModbusCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo,
                                              std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令

  if (templateinfo->baseInfo_.find("retry_times") != templateinfo->baseInfo_.end()) {
    board->retry_times_ = atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & 0x7F;
  }

  // check protocol
  if (board->board_info_->protocol == "") {
    if (templateinfo->baseInfo_.find("protocol") == templateinfo->baseInfo_.end()) {
      return false;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }
  return true;
}

int ModbusCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                                             std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  int addr = -1;

  if (absl::SimpleAtoi(params["addr"], &addr) == false) {
    return -1;
  }

  // 1,手动分组信息
  parseCommand(addr, board, templateinfo);

  struct templateSpot {
    int start_reg;
    int end_reg;
    int reg_size;
    int priority = 0;
    shared_ptr<Spot> spot_ptr;
  };

  map<int, vector<templateSpot>> code_group;
  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  // TODO：状态映射得考虑
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }
    string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc);

    string bitFiledTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Bit_Place);
    std::vector<std::string_view> bitFiled = absl::StrSplit(bitFiledTxt, absl::ByAnyChar("-"), absl::SkipEmpty());
    int bitOffset = 0;
    int bitSize = 0;
    if (bitFiled.size() >= 1) {
      absl::SimpleAtoi(bitFiled[0], &bitOffset);
      bitSize = 1;
    }
    if (bitFiled.size() >= 2) {
      absl::SimpleAtoi(bitFiled[1], &bitSize);
      bitSize = bitSize - bitOffset + 1;
    }

    spot->spot_parser_ =
        std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize);

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息

    string func_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_FunctionCode);  // 功能码
    int code = 0;
    if (absl::SimpleHexAtoi(func_code, &code) == false) {
      continue;
    }
    if (code <= 0) continue;

    string reg_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_REG_Code);  // 寄存器
    std::vector<std::string_view> reg_range = absl::StrSplit(reg_code, absl::ByAnyChar("-"), absl::SkipEmpty());
    if (reg_range.size() <= 0) continue;

    uint32_t start_reg = 0;
    uint32_t end_reg = 0;
    if (absl::SimpleAtoi(reg_range[0], &start_reg) == false) continue;

    if (reg_range.size() == 2) {
      if (absl::SimpleAtoi(reg_range[1], &end_reg) == false) continue;
    } else {
      end_reg = start_reg;
    }

    board->spotByIdx_[spot->id] = spot;

    bool match = false;
    for (auto &cmd : board->read_commands_) {
      auto cmdModbus = dynamic_pointer_cast<ModbusCommand>(cmd);
      cmdModbus->board_ = board;
      match = cmdModbus->TryPushSpot(spot, code, start_reg, end_reg);
      if (match) break;
    }

    //不在手动命令里面的测点，进入到自动构建的命令中去
    if (!match) {
      templateSpot t_spot;
      t_spot.spot_ptr = spot;
      t_spot.start_reg = start_reg;
      t_spot.end_reg = end_reg;
      t_spot.reg_size = end_reg - start_reg + 1;
      code_group[code].push_back(t_spot);
    }
  }

  int maxCount = MAX_REGISTER_COUNT;
  if (templateinfo->baseInfo_.find("command_max_register") != templateinfo->baseInfo_.end()) {
    maxCount = atoi(templateinfo->baseInfo_.at("command_max_register").c_str());
  }

  if (maxCount < 1) {
    maxCount = MAX_REGISTER_COUNT;
  }

  //自动构建读命令，
  // 尽量做到排在前面的测点优先采集，
  // TODO :现在还未考虑测点的优先级权重
  for (auto &item : code_group) {
    int code = item.first;

    auto &spotList = item.second;

    if (spotList.size() <= 0) continue;
    std::sort(spotList.begin(), spotList.end(),
              [](const templateSpot &a, const templateSpot &b) { return a.start_reg < b.start_reg; });

    std::shared_ptr<ModbusCommand> cmdAuto =
        std::make_shared<ModbusCommand>(board->board_info_->protocol, maxCount, addr, code);
    cmdAuto->board_ = board;
    for (auto &spotTpl : spotList) {
      if (cmdAuto->TryPushSpot(spotTpl.spot_ptr, code, spotTpl.start_reg, spotTpl.end_reg) == false) {
        board->read_commands_.push_back(cmdAuto);
        cmdAuto = std::make_shared<ModbusCommand>(board->board_info_->protocol, maxCount, addr, code);
        cmdAuto->board_ = board;
        cmdAuto->TryPushSpot(spotTpl.spot_ptr, code, spotTpl.start_reg, spotTpl.end_reg);
      }
    }
    board->read_commands_.push_back(cmdAuto);  // cmdAuto 里面不会为空
  }

  // 写测点并生成对应命令,校验测点合法性
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    auto spot = make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    string parseFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    string transform = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }

    string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc);
    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, 0, 0, false);

    string mapTxt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_StateMapp);  //状态映射
    std::vector<std::string_view> mapTxtList = absl::StrSplit(mapTxt, absl::ByAnyChar(";="), absl::SkipEmpty());

    int itmPairCnt = mapTxtList.size() / 2;

    for (int i = 0; i < itmPairCnt; ++i) {
      int itmV;
      if (absl::SimpleAtoi(mapTxtList[i * 2], &itmV)) {
        std::string itmK = std::string(mapTxtList[i * 2 + 1]);
        absl::StripAsciiWhitespace(&itmK);
        spot->stsMapper_[itmK] = itmV;
      }
    }

    string func_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_FunctionCode);  // 功能码
    int code = 0;

    absl::SimpleHexAtoi(func_code, &code);

    string reg_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_REG_Code);  // 寄存器

    std::vector<std::string_view> reg_range = absl::StrSplit(reg_code, absl::ByAnyChar("-"), absl::SkipEmpty());
    if (reg_range.size() <= 0) continue;

    int start_reg = 0;
    int end_reg = 0;
    auto var = absl::SimpleAtoi(reg_range[0], &start_reg);

    if (reg_range.size() == 2) {
      var = absl::SimpleAtoi(reg_range[1], &end_reg);
    } else {
      end_reg = start_reg;
    }

    std::shared_ptr<ModbusCommand> modbusCmd = make_shared<ModbusCommand>(
        ModbusMode::kModbusWrite, board->board_info_->protocol, addr, code, start_reg, end_reg - start_reg + 1);

    modbusCmd->board_ = board;
    modbusCmd->command_type_ = WriteCommand;

    modbusCmd->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = modbusCmd;
  }

  board->CompileFunc();
  return 0;
}

bool ModbusCommandBuilder::validateSpotInfo(Spot &spot) {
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