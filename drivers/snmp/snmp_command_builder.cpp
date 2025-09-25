

#include "snmp_command_builder.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <iostream>
#include <string_view>

#include "pkg/util/strings/x_split.h"
#include "protocol/snmp_command.h"
#include "protocol/snmp_packet.h"
#include "spot_build.h"
#include "util/util.h"
#include <regex>
#include "log/log.h"

using namespace xbrother;

bool SnmpCommandBuilder::buildBoardBaseInfo(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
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

static const std::regex oid_regex_builder  = std::regex("^[0-9.]+$");
int SnmpCommandBuilder::BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  buildBoardBaseInfo(templateinfo, board);
  int cmdID = 0;
  // concurrency=1;ip=192.168.14.46;port=8000;version=v2c;community=public
  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::string version = std::string(params["version"]);
  std::string community = std::string(params["community"]);

  std::string b_ip = std::string(params["ip"]);
  std::string b_port = std::string(params["port"]);
  if (params.find("transfer") != params.end()) {
    if (params["transfer"] == "UdpTransfer") {
      b_ip = "";
      b_port = "";
    }
  }
  if (community.find("|") != std::string::npos) {
    std::vector<std::string> community_params = absl::StrSplit(community, absl::ByAnyChar("|"));
    for (const auto &param : community_params) {
      if (param.find("concurrency") != std::string::npos) {
        auto concurrencyTxtIn = absl::StrReplaceAll(param, {{":", "="}});
        board->board_info_->protocol_param += concurrencyTxtIn + ";";
      }
    }
    // community = community_params[0];
  }
  if (version.empty() || community.empty()) {
    return -1;
  }
  int maxCount = 30;
  if (templateinfo->baseInfo_.find("max_oid_count") != templateinfo->baseInfo_.end()) {
    maxCount = atoi(templateinfo->baseInfo_.at("max_oid_count").c_str());
  }
  if (maxCount < 1) {
    maxCount = 30;
  }

  auto cmdTrap = std::make_shared<SnmpCommand>(CommandType::ReadCommand, version, community, maxCount, b_ip, b_port, true);
  cmdTrap->board_ = board;
  board->read_commands_.push_back(cmdTrap);

  auto cmdRegex = std::make_shared<SnmpCommand>(CommandType::ReadCommand, version, community, maxCount, b_ip, b_port, true);
  cmdRegex->board_ = board;
  board->read_commands_.push_back(cmdRegex);

  std::shared_ptr<SnmpCommand> cmdSnmp = nullptr;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->readSpot_[i], templateinfo->readH_, spot);
    //    std::string parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    std::string parseFunc = "Dummy";                                                             // 解析函数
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

    std::string oid_str = templateinfo->GetReadSpotPropertyValue(i, label::Label_OID);
    if (oid_str.empty()) {
      continue;
    }
    // oid最前面的符号，可有可无，但snmp库解析出的oid

    auto oid_strippre = absl::StripPrefix(oid_str, ".");
    auto oid_tripsuf = absl::StripSuffix(oid_strippre, ".");
    std::string oid(oid_tripsuf);
    // std::cout << "cmd builder oid:" << oid << std::endl;
    std::string flag = templateinfo->GetReadSpotPropertyValue(i, label::Label_Flag);
    if (!flag.empty() && 0 == strcmp(flag.c_str(), "trap")) {
      Debug("snmp spot build trap oid:{0}", oid);
      cmdTrap->TryPushSpot(spot, oid);
      cmdTrap->spotidToUnit_[spot->resource_id] = unitStr;
    } else if(false == std::regex_match(oid,oid_regex_builder )){
      Debug("snmp spot build regex oid:{0} transformFunc:{1}", oid, transformFunc);
      cmdRegex->TryPushSpot(spot, oid, true);
      cmdRegex->spotidToUnit_[spot->resource_id] = unitStr;
    }  else {
      Debug("snmp spot build read oid:{0}", oid);
      if (nullptr == cmdSnmp) {
        cmdSnmp = std::make_shared<SnmpCommand>(CommandType::ReadCommand, version, community, maxCount, b_ip, b_port);
        cmdSnmp->board_ = board;
        cmdSnmp->id_ = cmdID++;
      }
      if (cmdSnmp->TryPushSpot(spot, oid) == false) {
        board->read_commands_.push_back(cmdSnmp);
        cmdSnmp = std::make_shared<SnmpCommand>(CommandType::ReadCommand, version, community, maxCount, b_ip, b_port);
        cmdSnmp->board_ = board;
        cmdSnmp->id_ = ++cmdID;
        cmdSnmp->TryPushSpot(spot, oid);
        cmdSnmp->SetPriority(priority);
        cmdSnmp->spotidToUnit_[spot->resource_id] = unitStr;
      } else {
        cmdSnmp->SetPriority(priority);
        cmdSnmp->spotidToUnit_[spot->resource_id] = unitStr;
      }
    }

    board->spotByIdx_[spot->id] = spot;
  }
  if (nullptr != cmdSnmp) {
    board->read_commands_.push_back(cmdSnmp);
  }

  //写测点
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(*board, templateinfo->writeSpot_[i], templateinfo->writeH_, spot);

    std::string parseFunc = "Dummy";                                                             // 解析函数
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

    std::string oid_str = templateinfo->GetWriteSpotPropertyValue(i, label::Label_OID);
    if (oid_str.empty()) {
      // error
      continue;
    }
    auto oid_strippre = absl::StripPrefix(oid_str, ".");
    auto oid_tripsuf = absl::StripSuffix(oid_strippre, ".");
    std::string oid(oid_tripsuf);

    std::string val_t_str = templateinfo->GetWriteSpotPropertyValue(i, label::Label_DataType);
    SnmpValueType val_t_snmp = SVInt;
    if ((!val_t_str.empty()) && (0 == strcmp("int", val_t_str.c_str()))) {
      val_t_snmp = SVInt;
    }
    // snmp无float，float作为double写
    if ((!val_t_str.empty()) && (0 == strcmp("float", val_t_str.c_str()))) {
      val_t_snmp = SVFloat;
    }
    if ((!val_t_str.empty()) && (0 == strcmp("string", val_t_str.c_str()))) {
      val_t_snmp = SVString;
    }
    std::shared_ptr<SnmpCommand> cmdW = std::make_shared<SnmpCommand>(CommandType::WriteCommand, version, community, maxCount, b_ip, b_port, val_t_snmp);
    cmdW->board_ = board;
    cmdW->spots_.push_back(spot);
    cmdW->TryPushSpot(spot, oid);
    board->cmdById_[spot->resource_id] = cmdW;
  }

  board->CompileFunc();
  return 0;
}
