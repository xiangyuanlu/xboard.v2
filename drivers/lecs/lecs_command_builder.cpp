

#include "lecs_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <string_view>

#include "pkg/util/strings/x_split.h"
#include "protocol/lecs_command.h"
#include "protocol/lecs_packet.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool LecsCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

int LecsCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  int addr = -1;

  if (absl::SimpleAtoi(params["addr"], &addr) == false) {
    return -1;
  }
  int version = 0x21;

  if (auto kv = templateinfo->baseInfo_.find("command_version"); kv != templateinfo->baseInfo_.end()) {
    if (absl::SimpleHexAtoi(kv->second, &version) == false) {
      return -1;
    }
  }
  int RcmdID = 1;
  auto cmdLecs = std::make_shared<LecsCommand>(CommandType::ReadCommand, addr, version, 0, 0, 0, "");
  cmdLecs->board_ = board;
  cmdLecs->id_ = ++RcmdID;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);   // 解析函数
    std::string rateTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);     // 变比
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级
    std::string unitStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Units);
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

    std::string cid1Txt = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID1);  // CID1
    int cid1 = 0;
    if (!absl::SimpleHexAtoi(cid1Txt, &cid1)) {
      continue;
    }
    if (cid1 <= 0) continue;

    std::string cid2Txt = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID2);  // CID2
    int cid2 = 0;
    if (!absl::SimpleHexAtoi(cid2Txt, &cid2)) {
      continue;
    }
    if (cid2 <= 0) continue;

    std::string cmdInfoStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_CMDINFO);

    std::string sizeTxt = templateinfo->GetReadSpotPropertyValue(i, label::Label_ByteLength);
    std::vector<std::string_view> sizeTxtList = absl::StrSplit(sizeTxt, absl::ByAnyChar("-"), absl::SkipEmpty());

    int offset = -1;
    int byteSize = 0;

    if (sizeTxtList.size() == 1) {
      absl::SimpleAtoi(sizeTxtList[0], &byteSize);
    } else if (sizeTxtList.size() == 2) {
      absl::SimpleAtoi(sizeTxtList[0], &offset);
      absl::SimpleAtoi(sizeTxtList[1], &byteSize);
    }
    if (cmdLecs->TryPushSpot(spot, cid1, cid2, cmdInfoStr, offset, byteSize) == false) {
      board->read_commands_.push_back(cmdLecs);
      cmdLecs = std::make_shared<LecsCommand>(CommandType::ReadCommand, addr, version, 0, 0, 0, "");
      cmdLecs->board_ = board;
      cmdLecs->id_ = ++RcmdID;
      cmdLecs->TryPushSpot(spot, cid1, cid2, cmdInfoStr, offset, byteSize);
      cmdLecs->SetPriority(priority);
      cmdLecs->spotidToUnit_[spot->resource_id] = unitStr;
    } else {
      cmdLecs->SetPriority(priority);
      cmdLecs->spotidToUnit_[spot->resource_id] = unitStr;
    }
    board->spotByIdx_[spot->id] = spot;
  }

  board->read_commands_.push_back(cmdLecs);

  /*------------------------------------------write---------------------------------------------------*/
  /*--------------------------------------------------------------------------------------------------*/
  /*--------------------------------------------------------------------------------------------------*/
  /*--------------------------------------------------------------------------------------------------*/
  /*--------------------------------------------------------------------------------------------------*/
  /*--------------------------------------------------------------------------------------------------*/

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
    std::string cid1Txt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_CID1);  // CID1
    int cid1 = 0;
    if (!absl::SimpleHexAtoi(cid1Txt, &cid1)) {
      continue;
    }
    if (cid1 <= 0) continue;

    std::string cid2Txt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_CID2);  // CID2
    int cid2 = 0;
    if (!absl::SimpleHexAtoi(cid2Txt, &cid2)) {
      continue;
    }
    if (cid2 <= 0) continue;
    int cmdInfo = -1;
    std::string cmdInfoTxt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_CMDINFO);  // CMDINFO

    std::string sizeTxt = templateinfo->GetWriteSpotPropertyValue(i, label::Label_ByteLength);

    int size = 0;
    if (!absl::SimpleHexAtoi(sizeTxt, &size)) {
      continue;
    }
    if (size <= 0) continue;

    auto WcmdLecs = std::make_shared<LecsCommand>(CommandType::WriteCommand, addr, version, cid1, cid2, size, cmdInfoTxt);
    WcmdLecs->board_ = board;
    WcmdLecs->command_type_ = WriteCommand;
    WcmdLecs->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = WcmdLecs;
  }

  board->CompileFunc();

  return 0;
}
