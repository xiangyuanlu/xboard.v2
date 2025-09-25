

#include "localos_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/string_view.h>
#include <absl/strings/strip.h>

#include <iostream>
#include <string_view>

#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/localos_command.h"
#include "protocol/localosboard.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool LocalOSCommandBuilder::buildBoardBaseInfo(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
  board->is_capture_packet_ = false;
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
  if (auto kv = templateinfo->baseInfo_.find("retry_times");
      kv != templateinfo->baseInfo_.end()) {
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
  // 采集间隔
  board->board_info_->limit_interval =
      atoi(templateinfo->baseInfo_.at("limit_interval").c_str());

  return true;
}

int LocalOSCommandBuilder::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  Info("BuildSpotsCommands Start ...");
  buildBoardBaseInfo(templateinfo, board);

  // 1、解析命令sheet页数据
  std::string protocol = board->board_info_->protocol;
  std::vector<std::shared_ptr<ICommand>> &commands = board->read_commands_;
  // const std::vector<std::vector<std::string>> &cmds =
  templateinfo->command_;

  //只是用cmd[0]
  std::shared_ptr<LocalOSCommand> cmdManual =
      std::make_shared<LocalOSCommand>(CommandType::ReadCommand);

  std::string tempFolder = "/opt/log";
  if (templateinfo->baseInfo_.find("temporary_folder") !=
      templateinfo->baseInfo_.end()) {
    tempFolder = templateinfo->baseInfo_.at("temporary_folder");
  }
  LocalOSBoard::Instance()->SetTempFolder(tempFolder);
  LocalOSBoard::Instance()->SetBoardId(board->board_info_->resource_id);
  LocalOSBoard::Instance()->SetLimitInterval(
      board->board_info_->limit_interval);

  cmdManual->id_ = 0;
  cmdManual->board_ = board;
  cmdManual->command_type_ = ReadCommand;

  Info("BuildSpotsCommands readSpot:{}", templateinfo->readSpot_.size());
  // 2,读测点并分组命令,校验测点合法性
  for (size_t i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i],
                                 templateinfo->readH_, spot);
    cmdManual->TryPushSpot(spot);

    spot->command_id = cmdManual->id_;
    std::string cmdInfoStr =
        templateinfo->GetReadSpotPropertyValue(i, label::Label_FunctionCode);

    LocalOSBoard::Instance()->AddSpotCmdInfo(spot->id, spot->resource_id,
                                             cmdInfoStr);

    board->spotByIdx_[spot->id] = spot;
  }

  commands.push_back(cmdManual);

  board->CompileFunc();

  return 0;
}
