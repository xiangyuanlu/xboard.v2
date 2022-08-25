#include "iec61850_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <mutex>
#include <string_view>

#include "protocol/iec61850model.h"
#include "protocol/iec61850report.h"
#include "protocol/iec61850reportpool.h"
#include "protocol/iec61850singleconnection.h"
#include "iec61850_board.h"
#include "iostream"
#include "protocol/iec61850_command.h"
#include "spot_value_manager.h"
#include "util/util.h"

// transfer=UdpServerTransfer;port=162;timeout=4000
IEC61850Agent::IEC61850Agent(const std::string& params, IBlobPusher* iblobpusher, std::function<int(IBlobPusher*)> blobDestroy)
    : AbstractAgent(params), iblobpusher(iblobpusher), blobDestroy(blobDestroy) {}

IEC61850Agent::~IEC61850Agent() { blobDestroy(iblobpusher); }

// 判读是否要新建一个agent
// 因为iec61850暂时支持一种通信协议mms，所以全部的board都放入同一个agent内，即返回0
int IEC61850Agent::Match(std::string params) { return 0; }

int IEC61850Agent::DelBoard(std::string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    auto iec61850_board = std::static_pointer_cast<IEC61850Board>(brd->second);
    iec61850_board->model->conn->Close();
    iec61850_board->model->conn->exit();
    for (auto& bus : iec61850_board->model->businessPool) {
      bus.second->exit();
    }
    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }

  return 0;
}

int IEC61850Agent::AddBoard(std::shared_ptr<Board> board) {
  /* 1. 读board的信息*/
  std::lock_guard<std::mutex> lock(mtx_boards_);

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> p_params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  std::string a_ip = std::string(params["ip1"]);
  std::string b_ip = std::string(params["ip2"]);
  std::string port = std::string(params["port"]);
  std::string b_instance = std::string(p_params["instance"]);

  /* 2. 建立模型和连接 */
  std::shared_ptr<iec61850::IConnection> conn;
  if (b_ip.empty()) {
    std::cout << "single network" << std::endl;
    conn = std::make_shared<iec61850Singleconnection>();
  } else {
    conn = std::make_shared<iec61850connection>();
  }

  auto model = new iec61850model(b_instance, board.get(), conn);
  auto err = conn->Connect(a_ip, b_ip, std::atoi(port.c_str()));
  if (err != IED_ERROR_OK) {
    std::cout << "connect err = " << err << std::endl;
  }

  /* 3. 注册业务的builder */
  model->withBusinesses(iec61850reportpool::build);
  model->withBusinesses(iec61850filecontrollor::build);
  model->withBusinesses(iec61850controller::build);

  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  iec61850_board->model = std::shared_ptr<iec61850model>(model);

  model->buildBusinesses();

  for (auto& business : model->businessPool) {
    business.second->start();
  }

  iec61850_board->iec61850status_ = XbrotherStatus::Normal;

  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;  // 设置从 boardid 找到 board
  board->agent_ = weak_from_this();
  model->board = board.get();

  return 0;
}
