

#include "iec104_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/string_view.h>
#include <absl/strings/strip.h>

#include <iostream>
#include <string_view>

#include "iec104/iec104board.h"
#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/iec104_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool Iec104CommandBuilder::buildBoardBaseInfo(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 3;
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
  if (retryCntParm != 0) {
    board->retry_times_ = retryCntParm;
  }
  if (maps.find("product_id") != maps.end()) {
     board->board_info_->product_id = maps["product_id"];
  }
  board->is_capture_packet_ = false;
  // 采集间隔
  board->board_info_->limit_interval =
      atoi(templateinfo->baseInfo_.at("limit_interval").c_str());

  return true;
}

int Iec104CommandBuilder::BuildSpotsCommands(
    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  Info("BuildSpotsCommands Start ...{}",
       board->board_info_->transfer_param.c_str());
  buildBoardBaseInfo(templateinfo, board);

  std::map<absl::string_view, absl::string_view> params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  Debug("BuildSpotsCommands protocol_param:%s",
        board->board_info_->protocol_param.c_str());

  auto iec104model = std::make_shared<IEC104model>();

  iec104model->InitParam(board->board_info_->transfer_param,
                         board->board_info_->resource_id,
                         board->board_info_->limit_interval);

  int addr = -1;
  if (absl::SimpleAtoi(params["addr"], &addr) == false) {
    return -1;
  }
  iec104model->iConfig_Addr = addr;
  Debug("BuildSpotsCommands addr:{}", params["addr"]);

  int iACK = 8;
  if (templateinfo->baseInfo_.find("infoACK") !=
      templateinfo->baseInfo_.end()) {
    iACK = atoi(templateinfo->baseInfo_.at("infoACK").c_str());
  }
  iec104model->iConfig_ACKCount = iACK;

  int iNoResponseReconnect = 120;
  if (templateinfo->baseInfo_.find("noresponse_reconnect") !=
      templateinfo->baseInfo_.end()) {
    iNoResponseReconnect =
        atoi(templateinfo->baseInfo_.at("noresponse_reconnect").c_str());
  }
  iec104model->iConfig_NoResponseReconnect = iNoResponseReconnect;

  // 1、解析命令sheet页数据
  std::string protocol = board->board_info_->protocol;
  std::vector<std::shared_ptr<ICommand>> &commands = board->read_commands_;
  const std::vector<std::vector<std::string>> &cmds = templateinfo->command_;

  //只是用cmd[0]
  std::shared_ptr<Iec104Command> cmdManual =
      std::make_shared<Iec104Command>(CommandType::ReadCommand);

  iec104model->cmdInfosVec.clear();
  for (const auto &cmdArgs : cmds) {
    if (cmdArgs.size() < 4) continue;  //手动命令列表至少有3列
    if (cmdArgs[0].empty() || cmdArgs[1].empty()) continue;

    int code = 0;
    if (absl::SimpleAtoi(cmdArgs[0], &code) == false) continue;

    RequestType reqType;
    std::string cmdName = cmdArgs[1];
    if (code == 0) {
      reqType = RequestType::UStart;
    } else if (code == 1) {
      reqType = RequestType::IAllCallStart;
    } else if (code == 2) {
      reqType = RequestType::IAllCallStartElectric;
    } else if (code == 3) {
      reqType = RequestType::UTest;
    } else {
      reqType = RequestType::SInfoACK;
    }

    int nextExecTime = 0;
    if (absl::SimpleAtoi(cmdArgs[3], &nextExecTime) == false) continue;

    auto cmdStruct = std::make_shared<Iec104CommandInfo>();
    cmdStruct->reqType = reqType;
    cmdStruct->nextExecTime = nextExecTime;
    cmdStruct->execTime = 0;
    iec104model->cmdInfosVec.push_back(cmdStruct);
  }

  cmdManual->id_ = 0;
  cmdManual->board_ = board;
  cmdManual->command_type_ = ReadCommand;
  // 2,读测点并分组命令,校验测点合法性
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i],
                                 templateinfo->readH_, spot);
    cmdManual->TryPushSpot(spot);

    spot->command_id = cmdManual->id_;
    std::string cmdInfoStr =
        templateinfo->GetReadSpotPropertyValue(i, label::Label_CMDINFO);

    iec104model->AddSpotCmdInfo(spot->id, spot->resource_id, cmdInfoStr);

    board->spotByIdx_[spot->id] = spot;
  }

  IEC104board::Instance()->AddModel(board->board_info_->resource_id,
                                    iec104model);
  commands.push_back(cmdManual);

  board->CompileFunc();

  return 0;
}
