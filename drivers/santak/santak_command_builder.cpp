

#include "santak_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <string_view>

#include "log/log.h"
#include "protocol/santak_command.h"
#include "protocol/santak_packet.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool SantakCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令

  //重试次数最大127
  if (auto kv = templateinfo->baseInfo_.find("retry_times"); kv != templateinfo->baseInfo_.end()) {
    int retryCnt = 1;
    if (absl::SimpleAtoi(kv->second, &retryCnt)) {
      board->retry_times_ = retryCnt & Board::MaxTryNum;
    } else {
      board->retry_times_ = 1;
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

int SantakCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  int RcmdID = 0;
  for (auto& cmdArgs : templateinfo->command_) {
    if (cmdArgs.size() < 5) continue;

    auto cmdSantak =
        std::make_shared<SantakCommand>(CommandType::ReadCommand, cmdArgs[0],
                                        cmdArgs[3], cmdArgs[2], cmdArgs[4]);

    cmdSantak->board_ = board;
    cmdSantak->id_ = ++RcmdID;
    board->read_commands_.push_back(cmdSantak);
  }

  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);   // 解析函数
    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);     // 变比
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级
    double rate = 1;
    if (absl::SimpleAtod(rateTxt, &rate) == false) {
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

    std::string cmdId = templateinfo->GetReadSpotPropertyValue(i, label::Label_CommandCode);          // 命令序号
    std::string spotIdInCmd = templateinfo->GetReadSpotPropertyValue(i, label::Label_TestPointCode);  // 测点序号
    int spotIdInCmdInt = 0;
    absl::SimpleAtoi(spotIdInCmd, &spotIdInCmdInt);
    for (auto& cmdR : board->read_commands_) {
      auto cmdSantak = std::dynamic_pointer_cast<SantakCommand>(cmdR);
      if (cmdSantak->TryPushSpot(spot, cmdId, spotIdInCmdInt)) {
        board->spotByIdx_[spot->id] = spot;
        cmdSantak->SetPriority(priority);
        break;
      }
    }
  }

  return 0;
}
