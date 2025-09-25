

#include "iio_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <string_view>

#include "pkg/util/strings/x_split.h"
#include "protocol/iio_command.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool IIOCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

  if (templateinfo->baseInfo_.find("retry_times") != templateinfo->baseInfo_.end()) {
    board->retry_times_ = atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & Board::MaxTryNum;
    if (board->retry_times_ < retryCntParm) {
      board->retry_times_ = retryCntParm & Board::MaxTryNum;
    }
  } else {
    if (retryCntParm != 0) {
      board->retry_times_ = retryCntParm;
    } else {
      board->retry_times_ = 3;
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

int IIOCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  std::string protocol = board->board_info_->protocol;

  auto cmdIIO = std::make_shared<IIOCommand>(protocol, CommandType::ReadCommand);
  cmdIIO->id_ = 0;
  cmdIIO->board_ = board;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = "Dummy";                                                          // templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(rateTxt, &rate) == false) {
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

    spot->spot_parser_ =
        std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize);

    std::string f1Txt = absl::AsciiStrToLower(templateinfo->GetReadSpotPropertyValue(i, label::Label_Field1));  // 字段1
    std::string f2Txt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field2);                         // 字段2
    std::string f3Txt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field3);                         // 字段3
    std::string f4Txt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field4);                         // 字段4
    if (cmdIIO->TryPushSpot(spot, f1Txt, f2Txt, f3Txt, f4Txt) == false) {
      board->read_commands_.push_back(cmdIIO);
      cmdIIO = std::make_shared<IIOCommand>(protocol, CommandType::ReadCommand);
      cmdIIO->board_ = board;
      cmdIIO->command_type_ = CommandType::ReadCommand;
      cmdIIO->TryPushSpot(spot, f1Txt, f2Txt, f3Txt, f4Txt);
    }
    board->spotByIdx_[spot->id] = spot;
  }
  board->read_commands_.push_back(cmdIIO);

  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    std::string parseFunc = "Dummy";                                                             // templateinfo->GetWriteSpotPropertyValue(i, label::Label_ParseFunc);  //
                                                                                                 // 解析函数
    std::string transform = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Transform);  // 变比
    double rate = 1;
    if (absl::SimpleAtod(transform, &rate) == false) {
      rate = 1;
    }

    std::string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, 0, 0, false);
    std::shared_ptr<IIOCommand> iioCmd = std::make_shared<IIOCommand>(protocol, CommandType::WriteCommand);
    iioCmd->board_ = board;
    iioCmd->command_type_ = CommandType::WriteCommand;
    std::string f1Txt =
        absl::AsciiStrToLower(templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field1));  // 字段1
    std::string f2Txt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field2);         // 字段2
    std::string f3Txt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field3);         // 字段3
    std::string f4Txt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field4);

    iioCmd->TryPushSpot(spot, f1Txt, f2Txt, f3Txt, f4Txt);

    board->cmdById_[spot->resource_id] = iioCmd;
  }

  board->CompileFunc();

  return 0;
}
