

#include "virtual_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <string_view>

#include "internal/pkg/env/env.h"
#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/virtual_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool VirtualCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

int VirtualCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);
  nlohmann::json jsLimit;
  std::string limit_path = "/xbrother/data/limit/" + board->board_info_->resource_id + ".json";
  bool is_exist = false;
  if (access(limit_path.c_str(), F_OK) == 0) {
    is_exist = true;
  } else {
    std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
    limit_path = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/limit/" + board->board_info_->resource_id + ".json";
    if (access(limit_path.c_str(), F_OK) == 0) is_exist = true;
  }
  if (is_exist) {
    try {
      std::ifstream(limit_path) >> jsLimit;
    } catch (const std::exception& e) {
      is_exist = false;
      Error("parse limit file failed! path:{} ", limit_path);
    }
  }

  int spotLimit = 50;
  int cmdID = 0;
  auto cmdVirtual = std::make_shared<VirtualCommand>(CommandType::ReadCommand, spotLimit);
  cmdVirtual->board_ = board;
  cmdVirtual->id_ = ++cmdID;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    float lower = 0;
    float upper = 100;
    auto spot = std::make_shared<virtual_spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);
    board->spotByIdx_[spot->id] = spot;
    if (spot->spot_type == XbrotherSpotType::SControl) {
      switch (spot->value_type) {
        case XbrotherValueType::VInt:
          spot->lastValue_ = int64_t(0);
          break;
        case XbrotherValueType::VFloat:
          spot->lastValue_ = double(0);
          break;
        case XbrotherValueType::VString:
          spot->lastValue_ = "0";
          break;
        default:
          break;
      }
    }

    if (is_exist) {
      try {
        upper = jsLimit[spot->resource_id]["upperlimit"];
        lower = jsLimit[spot->resource_id]["lowerlimit"];
      } catch (const std::exception& e) {
        is_exist = false;
        lower = 0;
        upper = 100;
        jsLimit[spot->resource_id]["upperlimit"] = upper;
        jsLimit[spot->resource_id]["lowerlimit"] = lower;
        Error("no such resourceid in limit file:{} ", spot->resource_id);
      }
    } else {
      jsLimit[spot->resource_id]["upperlimit"] = upper;
      jsLimit[spot->resource_id]["lowerlimit"] = lower;
    }
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级
    int priority = 0;
    if (absl::SimpleAtoi(priorityStr, &priority) == false) {
      priority = 0;
    }
    if (cmdVirtual->TryPushSpot(spot, lower, upper) == false) {
      board->read_commands_.push_back(cmdVirtual);
      cmdVirtual = std::make_shared<VirtualCommand>(CommandType::ReadCommand, spotLimit);
      cmdVirtual->board_ = board;
      cmdVirtual->id_ = ++cmdID;
      cmdVirtual->TryPushSpot(spot, lower, upper);
      cmdVirtual->SetPriority(priority);
    } else {
      cmdVirtual->SetPriority(priority);
    }
  }
  board->read_commands_.push_back(cmdVirtual);
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    float lower = 0;
    float upper = 100;
    auto spot = std::make_shared<virtual_spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);
    board->spotByIdx_[spot->id] = spot;
    cmdVirtual = std::make_shared<VirtualCommand>(CommandType::WriteCommand, 1);
    cmdVirtual->board_ = board;
    cmdVirtual->id_ = ++cmdID;
    cmdVirtual->TryPushSpot(spot, lower, upper);
    board->cmdById_[spot->resource_id] = cmdVirtual;
  }
  if (!is_exist) {
    if (access("/xbrother/data/oplog.db", F_OK) == 0) {
      if (access("/xbrother/data/limit", F_OK) != 0) system("mkdir -p /xbrother/data/limit");
      std::ofstream("/xbrother/data/limit/" + board->board_info_->resource_id + ".json") << std::setw(4) << jsLimit;
    } else {
      std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
      std::string limitPath = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/limit";
      std::string limitCmd = "mkdir -p "+limitPath;
      if (access(limitPath.c_str(), F_OK) != 0) system(limitCmd.c_str());
      std::ofstream(limitPath + "/" + board->board_info_->resource_id + ".json") << std::setw(4) << jsLimit;
    }
  }

  return 0;
}
