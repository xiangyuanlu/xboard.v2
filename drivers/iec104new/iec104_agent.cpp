#include "iec104_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include "iec104_board.h"
#include "log/log.h"
#include "protocol/104connection.h"
#include "protocol/104manager.h"

Iec104Agent::Iec104Agent(const BoardInfo& info) : AbstractAgent(info) {
}

Iec104Agent::~Iec104Agent() {}

int Iec104Agent::AddBoard(std::shared_ptr<Board> board) {
  int ret = initIec104Board(board);
  if (ret != SUCCESS_X)
    return ret;

  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    board->agent_ = weak_from_this();
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;  // 设置从 boardid 找到 board
  }
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
  //先判断board状态再采集
  if (board->status_.Value() != XbrotherStatus::StopCollect) {
    iec104Board->manager->startCollect();
  }

  return 0;
}

int Iec104Agent::DelBoard(std::string resource_id) {
  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    {
      std::lock_guard<std::mutex> lock(mtx_boards_);
      brd->second->Deleted = true;
      brd->second->agent_.reset();
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
  } else {
    Info("can't find board {} ,del failed", resource_id);
    return NOT_EXIST_ERROR;
  }
  return SUCCESS_X;
}

int Iec104Agent::initIec104Board(std::shared_ptr<Board> board) {
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
  /* 1. 读board的信息*/

  std::map<std::string_view, std::string_view> transferParams =
      absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> protocolParams =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  /* 2. 建立模型和连接 */
  std::string ip1, ip2, ip3, ip4;
  int port1, port2, port3, port4, addr1, addr2, addr3, addr4;
  port1 = port2 = port3 = port4 = addr1 = addr2 = addr3 = addr4 = 0;
  //读取网络冗余组参数，除ip1、port1必须存在，其他连接不作要求
  ip1 = std::string(transferParams["ip1"]);
  ip2 = std::string(transferParams["ip2"]);
  ip3 = std::string(transferParams["ip3"]);
  ip4 = std::string(transferParams["ip4"]);
  if (absl::SimpleAtoi(transferParams["port1"], &port1) == false)
    return PARAMS_ERROR;
  absl::SimpleAtoi(transferParams["port2"], &port2);
  absl::SimpleAtoi(transferParams["port3"], &port3);
  absl::SimpleAtoi(transferParams["port4"], &port4);
  absl::SimpleAtoi(transferParams["addr1"], &addr1);
  absl::SimpleAtoi(transferParams["addr2"], &addr2);
  absl::SimpleAtoi(transferParams["addr3"], &addr3);
  absl::SimpleAtoi(transferParams["addr4"], &addr4);

  int k, w, t0, t1, t2, t3;
  //单模块上协议参数并入通信参数里，这里先从协议参数取，没有则查询通信参数
  if (absl::SimpleAtoi(protocolParams["k"], &k) == false)
    if (absl::SimpleAtoi(transferParams["k"], &k) == false)
      return PARAMS_ERROR;
  if (absl::SimpleAtoi(protocolParams["w"], &w) == false)
    if (absl::SimpleAtoi(transferParams["w"], &w) == false)
      return PARAMS_ERROR;
  if (absl::SimpleAtoi(protocolParams["t0"], &t0) == false)
    if (absl::SimpleAtoi(transferParams["t0"], &t0) == false)
      return PARAMS_ERROR;
  if (absl::SimpleAtoi(protocolParams["t1"], &t1) == false)
    if (absl::SimpleAtoi(transferParams["t1"], &t1) == false)
      return PARAMS_ERROR;
  if (absl::SimpleAtoi(protocolParams["t2"], &t2) == false)
    if (absl::SimpleAtoi(transferParams["t2"], &t2) == false)
      return PARAMS_ERROR;
  if (absl::SimpleAtoi(protocolParams["t3"], &t3) == false)
    if (absl::SimpleAtoi(transferParams["t3"], &t3) == false)
      return PARAMS_ERROR;

  int sizeofIOA = 0;
  if (absl::SimpleAtoi(protocolParams["sizeOfIOA"], &sizeofIOA) == false)
    if (absl::SimpleAtoi(transferParams["sizeOfIOA"], &sizeofIOA) == false)
      return PARAMS_ERROR;

  auto iec104manager = std::make_shared<ConnectionManager>(board);
  //构建滑动窗口参数
  auto apciParam = std::make_shared<CS104_APCIParameters>(k, w, t0, t1, t2, t3);
  //构建报文格式参数
  auto frameParam = std::make_shared<CS101_AppLayerParameters>(defaultAppLayerParameters);
  frameParam->sizeOfIOA = sizeofIOA;

  std::string defaultIP = "0.0.0.0";

  if (ip1.empty() || port1 <= 0)
    return PARAMS_ERROR;
  iec104manager->addConnection(board, ip1, port1, addr1, apciParam, frameParam);
  if (!ip2.empty() && port2 > 0 && ip2 != defaultIP)
    iec104manager->addConnection(board, ip2, port2, addr2, apciParam, frameParam);
  if (!ip3.empty() && port3 > 0 && ip3 != defaultIP)
    iec104manager->addConnection(board, ip3, port3, addr3, apciParam, frameParam);
  if (!ip4.empty() && port4 > 0 && ip4 != defaultIP)
    iec104manager->addConnection(board, ip4, port4, addr4, apciParam, frameParam);

  //采集间隔
  iec104manager->setlimitInterval(board->board_info_->limit_interval);
  //加载设备
  iec104Board->setManager(iec104manager);
  return SUCCESS_X;
}

int Iec104Agent::UpdateBoard(std::shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    // delete board
    if (auto brd = boards_by_id_.find(board->board_info_->resource_id);
        brd != boards_by_id_.end()) {
      brd->second->Deleted = true;
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
  }

  // add board
  AddBoard(board);
  return 0;
}

int Iec104Agent::InitAddBoard(std::shared_ptr<Board> board) {
  int ret = initIec104Board(board);
  if (ret != SUCCESS_X) return ret;

  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    board->agent_ = weak_from_this();
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] =
        board;  // 设置从 boardid 找到 board
  }
  return 0;
}

int Iec104Agent::StartCollectAfterInit() {
  if (isInit_) {
    return 0;
  }
  for (auto& board : boards_) {
    auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
    //先判断board状态再采集
    if (board->status_.Value() != XbrotherStatus::StopCollect) {
      iec104Board->manager->startCollect();
    }
  }
  isInit_ = true;
  return 0;
}