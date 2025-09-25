#include "universe_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <iostream>
#include <string_view>

#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/universe_command.h"
#include "protocol/universe_flow.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

//解析命令sheet页数据
bool UniverseCommandBuilder::parseCommand(std::shared_ptr<Board> board, std::shared_ptr<BoardTemplate> boardTpl) {
  // std::string protocol = board->board_info_->protocol;
  std::vector<std::shared_ptr<ICommand>> &commands = board->read_commands_;
  const std::vector<std::vector<std::string>> &cmds = boardTpl->command_;
  int cmdID = 0;
  std::shared_ptr<UniverseCommand> cmdManual;
  for (const auto &cmdArgs : cmds) {
    if (cmdArgs.size() < 3) continue;  //手动命令列表至少有3列
    if (cmdArgs[0].empty() || cmdArgs[1].empty()) continue;

    if (cmdManual == nullptr) {
      cmdManual = std::make_shared<UniverseCommand>(cmdArgs[0], board->board_info_->protocol_param, board->board_info_->transfer_param);
      cmdManual->id_ = cmdID++;
      cmdManual->board_ = board;
    }
    if (cmdManual->ID() == cmdArgs[0]) {
      cmdManual->AddFlow(cmdArgs);
    } else {
      // commands.push_back(cmdManual);
      cmdManual = std::make_shared<UniverseCommand>(cmdArgs[0], board->board_info_->protocol_param, board->board_info_->transfer_param);
      cmdManual->board_ = board;
      cmdManual->id_ = cmdID++;
      cmdManual->AddFlow(cmdArgs);
    }
    if (cmdManual != nullptr) {
      if (cmdManual->Writable()) {
        controlCmds_[cmdManual->ID()] = cmdManual;
      } else {
        commands.push_back(cmdManual);
      }
    }
  }

  return true;
}

bool UniverseCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

  if (maps.find("product_id") == maps.end()) {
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
  return true;
}

int UniverseCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  // 1,手动分组信息
  parseCommand(board, templateinfo);

  // 2,读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);   // 解析函数
    std::string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);   // 变比
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级
    std::string unitStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Units);
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }
    std::string transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);

    int priority = 0;
    if (absl::SimpleAtoi(priorityStr, &priority) == false) {
      priority = 0;
    }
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

    //根据测点的code值，判断是否已经有命令，如果没有，则新建命令信息(TODO)

    std::string cmdId = templateinfo->GetReadSpotPropertyValue(i, "命令序号");  //读取命令序号

    std::string offsetTxt = templateinfo->GetReadSpotPropertyValue(i, "偏移量");

    std::string sizeTxt = templateinfo->GetReadSpotPropertyValue(i, "字节长度");

    int size = -1;
    absl::SimpleAtoi(sizeTxt, &size);
    if (size < 0) {
      size = 0;
    }

    board->spotByIdx_[spot->id] = spot;

    for (auto &cmd : board->read_commands_) {
      auto cmdUniverse = std::dynamic_pointer_cast<UniverseCommand>(cmd);
      bool match = cmdUniverse->TryPushSpot(spot, cmdId, offsetTxt, size);
      if (match) {
        cmdUniverse->SetPriority(priority);
        cmdUniverse->spotidToUnit_[spot->resource_id] = unitStr;
        break;
      }
    }
  }

  // 3 获取控制测点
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

    std::string bitFiledTxt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Bit_Place);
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

    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize, false);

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

    std::string cmdId = templateinfo->GetWriteSpotPropertyValue(i, "命令序号");  //读取命令序号

    std::string sizeTxt = templateinfo->GetWriteSpotPropertyValue(i, "字节长度");

    int size = -1;
    absl::SimpleAtoi(sizeTxt, &size);
    if (size < 0) {
      size = 0;
    }

    if (auto kv = controlCmds_.find(cmdId); kv != controlCmds_.end()) {
      auto cmdW = kv->second;

      auto cmdNew = std::make_shared<UniverseCommand>(*cmdW, size);
      cmdNew->board_ = board;
      cmdNew->TryPushSpot(spot, cmdId, "0", size);
      board->cmdById_[spot->resource_id] = cmdNew;
    }
  }
  board->CompileFunc();  //编译LUA
  return 0;
}

bool UniverseCommandBuilder::validateSpotInfo(Spot &spot) {
  if (spot.id < 1) {
    return false;
  }
  if (!spot.isDisplay) {
    return false;
  }
  return true;
}