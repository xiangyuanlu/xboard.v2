#include "assets_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <iostream>
#include <string_view>

#include "pkg/util/strings/x_split.h"
#include "protocol/assets_command.h"
#include "protocol/assets_packet.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

//解析命令sheet页数据
bool AssetsCommandBuilder::parseCommand(int addr, std::shared_ptr<Board> board, std::shared_ptr<BoardTemplate> boardTpl) {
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
    std::shared_ptr<AssetsCommand> cmdManual =
        std::make_shared<AssetsCommand>(CommandType::ReadCommand, cmdArgs[3], addr, code, regBegin, regEnd - regBegin + 1);

    cmdManual->board_ = board;
    cmdManual->id_ = cmdID++;
    cmdManual->command_type_ = ReadCommand;

    commands.push_back(cmdManual);
  }

  return true;
}

bool AssetsCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令

  // 解析参数到MAP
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

int AssetsCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  int addr = -1;

  if (absl::SimpleAtoi(params["addr"], &addr) == false) {
    return -1;
  }

  // 1,手动分组信息
  parseCommand(addr, board, templateinfo);

  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  // TODO：状态映射得考虑
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    std::string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }
    std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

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
      auto cmdModbus = std::dynamic_pointer_cast<AssetsCommand>(cmd);
      cmdModbus->board_ = board;
      match = cmdModbus->TryPushSpot(spot, code, start_reg, end_reg);
      if (match) break;
    }
  }

  //(资产条驱动不进行自动测点构建)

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

    std::shared_ptr<AssetsCommand> modbusCmd =
        std::make_shared<AssetsCommand>(CommandType::WriteCommand, board->board_info_->protocol, addr, code, start_reg, end_reg - start_reg + 1);

    modbusCmd->board_ = board;
    modbusCmd->command_type_ = WriteCommand;
    modbusCmd->TryPushSpot(spot, code, start_reg, end_reg);

    board->cmdById_[spot->resource_id] = modbusCmd;
  }

  board->CompileFunc();
  return 0;
}

bool AssetsCommandBuilder::validateSpotInfo(Spot &spot) {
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