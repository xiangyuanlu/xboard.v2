

#include "virtual_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <string_view>

#include "protocol/virtual_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool VirtualCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo,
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

int VirtualCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                                              std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  float lower;
  if (absl::SimpleAtof(params["lower_limit"], &lower) == false) {
    lower = 0;
  }
  float upper;
  if (absl::SimpleAtof(params["upper_limit"], &upper) == false) {
    upper = 100;
  }
  int spotLimit = 50;
  if (absl::SimpleAtoi(params["spot_num_limit"], &spotLimit) == false) {
    spotLimit = 50;
  }

  auto cmdVirtual = std::make_shared<VirtualCommand>(CommandType::ReadCommand, spotLimit, lower, upper);
  cmdVirtual->board_ = board;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string boundTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Boundary);  // 数值边界

    if (cmdVirtual->TryPushSpot(spot, boundTxt) == false) {
      board->read_commands_.push_back(cmdVirtual);
      cmdVirtual = std::make_shared<VirtualCommand>(CommandType::ReadCommand, spotLimit, lower, upper);
      cmdVirtual->board_ = board;
      cmdVirtual->TryPushSpot(spot, boundTxt);
    }
  }

  board->read_commands_.push_back(cmdVirtual);

  return 0;
}
