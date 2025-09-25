#include "modbus_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <iostream>
#include <string_view>

#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/modbus_command.h"
#include "protocol/modbus_packet.h"
#include "soemodbus/soe_command.h"
#include "spot_build.h"

using namespace xbrother;

//解析命令sheet页数据
bool ModbusCommandBuilder::parseCommand(int addr, std::shared_ptr<Board> board, std::shared_ptr<BoardTemplate> boardTpl) {
  std::string protocol = board->board_info_->protocol;
  std::vector<std::shared_ptr<ICommand>> &commands = board->read_commands_;
  const std::vector<std::vector<std::string>> &cmds = boardTpl->command_;

  int cmdID = 1;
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
    std::shared_ptr<ModbusCommand> cmdManual = std::make_shared<ModbusCommand>(CommandType::ReadCommand, protocol, addr, code, regBegin, regEnd - regBegin + 1);

    cmdManual->board_ = board;
    cmdManual->id_ = cmdID++;
    cmdManual->command_type_ = ReadCommand;

    commands.push_back(cmdManual);
  }

  // soe命令构建，使用独立的SOE命令SHEET
  if (boardTpl->SoeCommand_.size() > 0) {
    std::vector<std::shared_ptr<ICommand>> &commands = board->soe_read_commands_;
    const std::vector<std::vector<std::string>> &cmds = boardTpl->SoeCommand_;

    std::shared_ptr<SoeCommand> cmdManual;
    for (const auto &cmdArgs : cmds) {
      if (cmdArgs.size() < 3) continue;  //手动命令列表至少有3列
      if (cmdArgs[0].empty() || cmdArgs[1].empty()) continue;

      if (cmdManual == nullptr) {
        cmdManual = std::make_shared<SoeCommand>(cmdArgs[0], board->board_info_->protocol_param);
        cmdManual->board_ = board;
      }
      if (cmdManual->ID() == cmdArgs[0]) {
        cmdManual->AddFlow(cmdArgs);
      } else {
        commands.push_back(cmdManual);
        cmdManual = std::make_shared<SoeCommand>(cmdArgs[0], board->board_info_->protocol_param);
        cmdManual->board_ = board;
        cmdManual->AddFlow(cmdArgs);
      }
    }

    if (cmdManual != nullptr) {
      commands.push_back(cmdManual);
    }
  }

  return true;
}

bool ModbusCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令

  // 解析参数到MAP
  Info("transfer: {}", board->board_info_->transfer_param);
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(board->board_info_->transfer_param, ";", "=", maps);
  int retryCntParm = 1;
  if (maps.find("retry_times") == maps.end()) {
    retryCntParm = 0;
  } else {
    if (!absl::SimpleAtoi(maps["retry_times"], &retryCntParm)) {
      retryCntParm = 0;
    }
  }

  if (maps.find("product_id") != maps.end()) {
     board->board_info_->product_id = maps["product_id"];
  }

  //重试次数最大127
  if (auto kv = templateinfo->baseInfo_.find("retry_times"); kv != templateinfo->baseInfo_.end()) {
    int retryCnt = 1;
    if (absl::SimpleAtoi(kv->second, &retryCnt)) {
      if (retryCnt > retryCntParm) {
        board->retry_times_ = retryCnt & Board::MaxTryNum;
      } else {
        board->retry_times_ = retryCntParm & Board::MaxTryNum;
      }
    } else {
      if (retryCntParm != 0) {
        board->retry_times_ = retryCntParm;
      } else {
        board->retry_times_ = 3;
      }
    }
  } else {
    if (retryCntParm != 0) {
      board->retry_times_ = retryCntParm;
    } else {
      board->retry_times_ = 3;
    }
  }
  Info("retry_times: {}", board->retry_times_);

  // check protocol
  if (board->board_info_->protocol == "") {
    if (templateinfo->baseInfo_.find("protocol") == templateinfo->baseInfo_.end()) {
      return false;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }
  if (templateinfo->baseInfo_.find("lua_file") != templateinfo->baseInfo_.end()) {
    board->board_info_->reserved_fields["lua_file"] = templateinfo->baseInfo_.at("lua_file");
  }
  return true;
}

int ModbusCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  int addr = -1;

  if (absl::SimpleAtoi(params["addr"], &addr) == false) {
    addr = 1;
    Error("addr is empty, default 1");
  }

  // 1,手动分组信息
  parseCommand(addr, board, templateinfo);

  struct templateSpot {
    int start_reg;
    int end_reg;
    int reg_size;
    int priority = 0;
    std::shared_ptr<Spot> spot_ptr;
  };

  std::map<int, std::vector<std::shared_ptr<templateSpot>>> code_group;
  std::unordered_map<std::shared_ptr<templateSpot>, int> spot_priority;
  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  // TODO：状态映射得考虑
  std::map<std::string, std::string> spot_unit_;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);   // 解析函数
    std::string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);   // 变比
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级
    std::string unitStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Units);
    std::string productID = templateinfo->GetReadSpotPropertyValue(i, label::Label_Product_ID);
    std::string xblinkID = templateinfo->GetReadSpotPropertyValue(i, label::Label_XBlink_ID);
    spot->product_id = productID;
    spot->xblink_id = xblinkID;
    spot_unit_[spot->resource_id] = unitStr;
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }
    std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    int priority = 0;
    if (absl::SimpleAtoi(priorityStr, &priority) == false) {
      priority = 0;
    }

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);

    std::string bitFiledTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Bit_Place);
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

    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize);

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息

    std::string func_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_FunctionCode);  // 功能码
    int code = 0;
    if (absl::SimpleHexAtoi(func_code, &code) == false) {
      continue;
    }
    if (code <= 0) continue;

    std::string reg_code = templateinfo->GetReadSpotPropertyValue(i, label::Label_REG_Code);  // 寄存器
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
      auto cmdModbus = std::dynamic_pointer_cast<ModbusCommand>(cmd);
      cmdModbus->board_ = board;
      match = cmdModbus->TryPushSpot(spot, code, start_reg, end_reg);
      if (match) {
        cmdModbus->SetPriority(priority);
        cmdModbus->spotidToUnit_[spot->resource_id] = unitStr;
        break;
      }
    }

    //不在手动命令里面的测点，进入到自动构建的命令中去
    if (!match) {
      auto t_spot = std::make_shared<templateSpot>();
      t_spot->spot_ptr = spot;
      t_spot->start_reg = start_reg;
      t_spot->end_reg = end_reg;
      t_spot->reg_size = end_reg - start_reg + 1;
      code_group[code].push_back(t_spot);
      spot_priority.emplace(t_spot, priority);
    }
  }

  int maxCount = 127;
  if (templateinfo->baseInfo_.find("command_max_register") != templateinfo->baseInfo_.end()) {
    maxCount = atoi(templateinfo->baseInfo_.at("command_max_register").c_str());
  }

  if (maxCount < 1) {
    maxCount = 127;
  }

  //自动构建读命令，
  // 尽量做到排在前面的测点优先采集，
  // TODO :现在还未考虑测点的优先级权重

  for (auto &item : code_group) {
    int code = item.first;

    auto &spotList = item.second;

    if (spotList.size() <= 0) continue;
    std::sort(spotList.begin(), spotList.end(), [](std::shared_ptr<templateSpot> a, std::shared_ptr<templateSpot> b) { return a->start_reg < b->start_reg; });

    std::shared_ptr<ModbusCommand> cmdAuto = std::make_shared<ModbusCommand>(board->board_info_->protocol, maxCount, addr, code);
    cmdAuto->board_ = board;
    cmdAuto->id_ = board->read_commands_.size() + 1;
    for (auto &spotTpl : spotList) {
      if (cmdAuto->TryPushSpot(spotTpl->spot_ptr, code, spotTpl->start_reg, spotTpl->end_reg) == false) {
        board->read_commands_.push_back(cmdAuto);
        cmdAuto = std::make_shared<ModbusCommand>(board->board_info_->protocol, maxCount, addr, code);
        cmdAuto->board_ = board;
        cmdAuto->id_ = board->read_commands_.size() + 1;
        cmdAuto->TryPushSpot(spotTpl->spot_ptr, code, spotTpl->start_reg, spotTpl->end_reg);
        cmdAuto->SetPriority(spot_priority[spotTpl]);
        cmdAuto->spotidToUnit_[spotTpl->spot_ptr->resource_id] = spot_unit_[spotTpl->spot_ptr->resource_id];
      } else {
        cmdAuto->SetPriority(spot_priority[spotTpl]);
        cmdAuto->spotidToUnit_[spotTpl->spot_ptr->resource_id] = spot_unit_[spotTpl->spot_ptr->resource_id];
      }
    }

    board->read_commands_.push_back(cmdAuto);  // cmdAuto 里面不会为空
  }

  // 写测点并生成对应命令,校验测点合法性
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    std::string parseFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    std::string transform = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }

    std::string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, 0, 0, false);

    std::string mapTxt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_StateMapp);  //状态映射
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

    std::string func_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_FunctionCode);  // 功能码
    int code = 0;

    absl::SimpleHexAtoi(func_code, &code);

    std::string reg_code = templateinfo->GetWriteSpotPropertyValue(i, label::Label_REG_Code);  // 寄存器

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

    std::shared_ptr<ModbusCommand> modbusCmd =
        std::make_shared<ModbusCommand>(CommandType::WriteCommand, board->board_info_->protocol, addr, code, start_reg, end_reg - start_reg + 1);

    modbusCmd->board_ = board;
    modbusCmd->command_type_ = WriteCommand;

    modbusCmd->TryPushSpot(spot, code, start_reg, end_reg);
    board->cmdById_[spot->resource_id] = modbusCmd;
  }

  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  for (int i = 0; i < templateinfo->SoeReadSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->SoeReadSpot_[i], templateinfo->SoeReadH_, spot);

    std::string parseFunc = templateinfo->GetSoeReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    std::string transform = templateinfo->GetSoeReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }
    std::string transformFunc = templateinfo->GetSoeReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);

    std::string bitFiledTxt = templateinfo->GetSoeReadSpotPropertyValue(i, label::Label_Bit_Place);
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

    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize);

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息

    std::string cmdId = templateinfo->GetSoeReadSpotPropertyValue(i, "命令序号");  //读取命令序号

    std::string offsetTxt = templateinfo->GetSoeReadSpotPropertyValue(i, "偏移量");

    std::string sizeTxt = templateinfo->GetSoeReadSpotPropertyValue(i, "字节长度");

    int size = -1;
    absl::SimpleAtoi(sizeTxt, &size);
    if (size < 0) {
      size = 0;
    }

    board->spotByIdx_[spot->id] = spot;

    for (auto &cmd : board->soe_read_commands_) {
      auto cmdSoe = std::dynamic_pointer_cast<SoeCommand>(cmd);
      bool match = cmdSoe->TryPushSpot(spot, cmdId, offsetTxt, size);
      if (match) break;
    }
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
