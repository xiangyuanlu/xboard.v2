#include "lecs_spots_commands_builder.h"

#include <spdlog/spdlog.h>

#include <unordered_map>

#include "../pkg/codec/codecmanager.h"
#include "../pkg/spot_build.h"
#include "protocol/lecs_packet.h"

using namespace xbrother;

void SplitString(const std::string &src, char delimiter, bool oneFlag, std::vector<std::string> &v) {
  std::string::size_type pos1, pos2;
  size_t len = src.length();
  pos2 = src.find(delimiter);
  if (std::string::npos == pos2) {
    v.push_back(src);
    return;
  }
  pos1 = 0;
  while (std::string::npos != pos2) {
    v.emplace_back(src.substr(pos1, pos2 - pos1));
    pos1 = pos2 + 1;
    if (oneFlag) {
      break;
    }
    pos2 = src.find(delimiter, pos1);
  }
  if (pos1 != len) {
    v.emplace_back(src.substr(pos1));
  }
}

void SplitStringToMap(const std::string &src, char first, char second, std::unordered_map<std::string, std::string> &kv) {
  std::vector<std::string> split_first, split_second;

  SplitString(src, first, false, split_first);
  for (auto &i : split_first) {
    if (!split_second.empty()) {
      split_second.erase(split_second.begin(), split_second.end());
    }
    SplitString(i, second, true, split_second);
    if (split_second.size() == 1) {
      kv[i] = split_second[0];
    } else if (split_second.size() == 2) {
      kv[split_second[0]] = split_second[1];
    }
  }
}

int LecsSpotsCommands::BuildSpotsCommands(

    std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) {
  board->retry_times_ = 1;
  board->is_capture_packet_ = false;
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令
  if (templateinfo->baseInfo_.find("retry_times") != templateinfo->baseInfo_.end()) {
    board->retry_times_ = atoi(templateinfo->baseInfo_.at("retry_times").c_str()) & 0x7F;
  }

  // check protocol
  if (board->board_info_->protocol == "") {
    if (templateinfo->baseInfo_.find("protocol") == templateinfo->baseInfo_.end()) {
      SPDLOG_ERROR("cannot find protocol");
      return -1;
    }
    board->board_info_->protocol = templateinfo->baseInfo_.at("protocol");
  }

  // 根据protocol_param 分割出addr
  std::unordered_map<std::string, std::string> paramMap;
  SplitStringToMap(board->board_info_->protocol_param, ';', '=', paramMap);
  if (paramMap.find("addr") == paramMap.end()) {
    SPDLOG_ERROR("addr params is null ,cannot creat command!");
    return -1;
  }
  int addr = atoi(paramMap["addr"].c_str());
  int ver = 0x21;
  //从点表获取版本号
  if (templateinfo->baseInfo_.find("command_version") != templateinfo->baseInfo_.end()) {
    sscanf(templateinfo->baseInfo_.at("command_version").c_str(), "%x", &ver);
  }

  //读命令构建
  std::string cid1, cid2, cmdinfo;
  std::shared_ptr<Command> cmd_ptr = nullptr;
  for (int i = 0; i < templateinfo->readSpot_.size(); i++) {
    if (!validateSpotInfo(i, templateinfo)) {
      SPDLOG_WARN("read spot info validate failed({0},index={1})", templateinfo->GetReadSpotPropertyValue(i, label::Label_StandardID), i);
      continue;
    }
    if (cid1 != templateinfo->GetReadSpotPropertyValue(i, label::Label_CID1) || cid2 != templateinfo->GetReadSpotPropertyValue(i, label::Label_CID2) ||
        cmdinfo != templateinfo->GetReadSpotPropertyValue(i, label::Label_CMDINFO)) {
      cid1 = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID1);
      cid2 = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID2);
      cmdinfo = templateinfo->GetReadSpotPropertyValue(i, label::Label_CMDINFO);
      if (cmd_ptr != nullptr) {
        board->read_commands_.push_back(cmd_ptr);
      }
      //构建新的命令
      cmd_ptr = std::make_shared<Command>();
      cmd_ptr->command_type_ = ReadCommand;
      auto req = std::make_shared<LecsReadSendPacket>();
      auto resp = std::make_shared<LecsReadRecvPacket>();
      req->addr = addr;
      req->ver = ver;
      req->cid1 = std::atoi(cid1.c_str());
      req->cid2 = std::atoi(cid2.c_str());
      req->check_func = GetCheckFunc("checksum");
      req->encode_func = GetEncode("LecsLen");
      resp->addr = addr;
      resp->ver = ver;
      resp->cid1 = std::atoi(cid1.c_str());
      resp->decode_func = GetDecode("LecsLen");
      resp->check_func = GetCheckFunc("checksum");
      cmd_ptr->request_ = req;
      cmd_ptr->response_ = resp;
    }

    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(templateinfo->readSpot_[i], templateinfo->readH_, spot);

    auto parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    auto transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double d = atof(transform.c_str());
    auto transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto spot_parser = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);
    spot->spot_parser_ = spot_parser;

    cmd_ptr->spots_.push_back(spot);
    board->read_spots_.push_back(spot);
  }

  board->read_commands_.push_back(cmd_ptr);
  cmd_ptr = nullptr;

  //写命令构建
  for (int i = 0; i < templateinfo->writeSpot_.size(); i++) {
    if (!validateSpotInfo(i, templateinfo)) {
      SPDLOG_WARN("read spot info validate failed({0},index={1})", templateinfo->GetReadSpotPropertyValue(i, label::Label_StandardID), i);
      continue;
    }
    cid1 = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID1);
    cid2 = templateinfo->GetReadSpotPropertyValue(i, label::Label_CID2);
    cmdinfo = templateinfo->GetReadSpotPropertyValue(i, label::Label_CMDINFO);
    cmd_ptr = std::make_shared<Command>();
    cmd_ptr->command_type_ = ReadCommand;
    auto req = std::make_shared<LecsReadSendPacket>();
    auto resp = std::make_shared<LecsReadRecvPacket>();
    req->addr = addr;
    req->ver = ver;
    req->cid1 = std::atoi(cid1.c_str());
    req->cid2 = std::atoi(cid2.c_str());
    req->check_func = GetCheckFunc("checksum");
    req->encode_func = GetEncode("LecsLen");
    resp->addr = addr;
    resp->ver = ver;
    resp->cid1 = std::atoi(cid1.c_str());
    resp->decode_func = GetDecode("LecsLen");
    resp->check_func = GetCheckFunc("checksum");
    cmd_ptr->request_ = req;
    cmd_ptr->response_ = resp;
    auto spot = std::make_shared<Spot>();
    // build base spot info
    SpotBuilderHelper::BuildSpot(templateinfo->readSpot_[i], templateinfo->readH_, spot);

    auto parseFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_ParseFunc);  // 解析函数
    auto transform = templateinfo->GetReadSpotPropertyValue(i, label::Label_Transform);  // 变比
    double d = atof(transform.c_str());
    auto transformFunc = templateinfo->GetReadSpotPropertyValue(i, label::Label_TransformFunc);  // 转换函数

    auto spot_parser = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);
    spot->spot_parser_ = spot_parser;

    cmd_ptr->spots_.push_back(spot);
    board->write_commands_.push_back(cmd_ptr);
    board->write_spots_.push_back(spot);
  }

  return 0;
}

bool LecsSpotsCommands::validateSpotInfo(int &index, std::shared_ptr<BoardTemplate> &templateinfo) {
  if (templateinfo->GetReadSpotPropertyValue(index, label::Label_CID1) == "" || templateinfo->GetReadSpotPropertyValue(index, label::Label_CID2) == "") {
    return false;
  }
  return true;
}