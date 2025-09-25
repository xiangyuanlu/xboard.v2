#include "http_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <absl/strings/ascii.h>
//#include <log/log.h>

#include <algorithm>
#include <iostream>
#include <string_view>

#include "dac_spot_parser.h"
#include "pkg/util/strings/x_split.h"
#include "protocol/http_command.h"
#include "protocol/http_packet.h"
#include "spot_build.h"
#include "util/util.h"

using namespace xbrother;

bool HttpCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

int HttpCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  int addr = -1;

  // 读取测点并分组命令,填充解析函数和解析参数，校验测点合法性
  // TODO：状态映射得考虑

  int RcmdID = 0;  //读命令ID
  std::shared_ptr<HttpCommand> cmdHttp = nullptr;
  std::map<std::string_view, std::string_view> transParams = absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  if (transParams["transfer"] != "TcpTransfer") return -1;

  std::string ip = (std::string)transParams["ip"];
  int port = -1;
  if (absl::SimpleAtoi(transParams["port"], &port) == false) {
    // Errorf("port illegle!");
    return -1;
  }

  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();

    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);

    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);   // 解析函数
    std::string transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);   // 变比
    std::string priorityStr = templateinfo->GetReadSpotPropertyValue(i, label::Label_Priority);  // 优先级

    int priority = 0;
    if (absl::SimpleAtoi(priorityStr, &priority) == false) {
      priority = 0;
    }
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

    if (parseFunc.find("DacJsonParse") != std::string::npos) {
      spot->spot_parser_ = std::make_shared<DacSpotParser>(spot, parseFunc);
    } else {
      spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, bitOffset, bitSize);
    }

    board->spotByIdx_[spot->id] = spot;
    std::string reqMethod = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field1);
    std::string reqPath = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field2);
    std::string checkCode = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field3);
    // std::string body = templateinfo->GetReadSpotPropertyValue(i, label::Label_Field4);
    if (reqMethod.empty() || reqPath.empty()) {
      if (cmdHttp == nullptr) {
        continue;
      }
      cmdHttp->spots_.push_back(spot);
      cmdHttp->SetPriority(priority);
      continue;
    }
    cmdHttp = std::make_shared<HttpCommand>(CommandType::ReadCommand, reqMethod, reqPath, ip, port, "", checkCode);
    cmdHttp->board_ = board;
    cmdHttp->id_ = RcmdID++;
    cmdHttp->spots_.push_back(spot);
    cmdHttp->SetPriority(priority);
    board->read_commands_.push_back(cmdHttp);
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

    std::string reqMethod = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field1);
    std::string transformFunc = templateinfo->GetWriteSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数
    bool decodeMode = absl::AsciiStrToUpper(reqMethod) == "GET" ? true : false;
    auto [mode, funcTransTxt] = board->AddTransFunc(transformFunc, spot->id);
    if (parseFunc.find("DacJsonParse") != std::string::npos) {
      spot->spot_parser_ = std::make_shared<DacSpotParser>(spot, parseFunc);
    } else {
      spot->spot_parser_ = std::make_shared<BinarySpotParser>(board, parseFunc, mode, funcTransTxt, rate, 0, 0, decodeMode);
    }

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
    std::string reqPath = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field2);
    std::string checkCode = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field3);
    std::string body = templateinfo->GetWriteSpotPropertyValue(i, label::Label_Field4);

    cmdHttp = std::make_shared<HttpCommand>(CommandType::WriteCommand, reqMethod, reqPath, ip, port, body, checkCode);
    cmdHttp->board_ = board;
    cmdHttp->command_type_ = WriteCommand;
    cmdHttp->spots_.push_back(spot);
    board->cmdById_[spot->resource_id] = cmdHttp;
  }

  board->CompileFunc();
  return 0;
}
