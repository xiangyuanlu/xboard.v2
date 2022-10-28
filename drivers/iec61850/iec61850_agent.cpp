#include "iec61850_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <mutex>
#include <string_view>

// #include "iec61850_board.h"
// #include "iostream"
// #include "protocol/iec61850_command.h"
// #include "protocol/iec61850model.h"
// #include "protocol/iec61850report.h"
// #include "protocol/iec61850reportpool.h"
// #include "protocol/iec61850singleconnection.h"
// #include "spot_value_manager.h"
// #include "util/util.h"

// transfer=UdpServerTransfer;port=162;timeout=4000
IEC61850Agent::IEC61850Agent(const std::string& params,
                             IBlobPusher* iblobpusher,
                             std::function<int(IBlobPusher*)> blobDestroy)
    : AbstractAgent(params),
      iblobpusher(iblobpusher),
      blobDestroy(blobDestroy) {
  iec61850_scheduler_ = std::make_shared<threadscheduler>(*this);
}

IEC61850Agent::~IEC61850Agent() { blobDestroy(iblobpusher); }

// 判读是否要新建一个agent
// 因为iec61850暂时支持一种通信协议mms，所以全部的board都放入同一个agent内，即返回0
int IEC61850Agent::Match(std::string params) { return 0; }

int IEC61850Agent::DelBoard(std::string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    auto iec61850_board = std::static_pointer_cast<IEC61850Board>(brd->second);
    // iec61850_board->model->conn->Close();
    iec61850_board->model->conn->exit();
    for (auto& bus : iec61850_board->model->businessPool) {
      bus.second->exit();
    }
    brd->second->Deleted = true;

    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
    this->ResetAgent();
  }

  return 0;
}

int IEC61850Agent::AddBoard(std::shared_ptr<Board> board) {
  /* 1. 读board的信息*/
  std::lock_guard<std::mutex> lock(mtx_boards_);

  std::map<std::string_view, std::string_view> t_params =
      absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> p_params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  /* 2. 建立模型和连接 */
  std::shared_ptr<iec61850::IConnection> conn;
  std::string a_ip, b_ip, port;
  if (std::string(t_params["transfer"]) == "TcpTransfer") {
    a_ip = std::string(t_params["ip"]);
    port = std::string(t_params["port"]);
    conn = std::make_shared<iec61850Singleconnection>();
  } else {
    a_ip = std::string(t_params["ip1"]);
    b_ip = std::string(t_params["ip2"]);
    port = std::string(t_params["port"]);
    conn = std::make_shared<iec61850connection>();
  }

  std::string b_instance = std::string(p_params["instance"]);
  std::string b_timezone = std::string(p_params["timezone"]);

  auto model = new iec61850model(b_timezone, b_instance, board.get(), conn);

  //加载设备
  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  iec61850_board->model = std::shared_ptr<iec61850model>(model);
  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] =
      board;  // 设置从 boardid 找到 board
  board->agent_ = weak_from_this();
  model->board = board.get();

  conn->model_ = iec61850_board->model;

  auto err = conn->Connect(a_ip, b_ip, std::atoi(port.c_str()));
  if (err != IED_ERROR_OK) {
    std::cout << "connect err = " << err << std::endl;
  }
  /* 3. 注册业务的builder */
  model->withBusinesses(iec61850reportpool::build);
  model->withBusinesses(iec61850filecontrollor::build);
  model->withBusinesses(iec61850controller::build);
  model->withBusinesses(iec61850writecontroller::build);
  std::cout << "创建写业务" << std::endl;
  model->withBusinesses(iec61850reader::build);
  std::cout << "创建读业务" << std::endl;

  // auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  // iec61850_board->model = std::shared_ptr<iec61850model>(model);

  model->buildBusinesses();

  for (auto& business : model->businessPool) {
    business.second->start();
  }

  if (board->status_.Value() == 255)
    iec61850_board->iec61850status_ = XbrotherStatus::Normal;
  else
    iec61850_board->iec61850status_ = board->status_.Value();

  // boards_.push_back(board);
  // boards_by_id_[board->board_info_->resource_id] =
  //     board;  // 设置从 boardid 找到 board
  // board->agent_ = weak_from_this();
  // model->board = board.get();

  // conn->model_ = iec61850_board->model;

  ResetAgent();
  return 0;
}

int IEC61850Agent::UpdateBoard(std::shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    // delete board
    if (auto brd = boards_by_id_.find(board->board_info_->resource_id);
        brd != boards_by_id_.end()) {
      brd->second->Deleted = true;
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }

    // add board
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }
  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  iec61850_board->iec61850status_ = XbrotherStatus::Normal;
  ResetAgent();
  return 0;
}
int IEC61850Agent ::ResetAgent() {
  for (auto& brd : boards_) {
    brd->Deleted = true;
  }
  iec61850_scheduler_->Concurrency(0);  //停止所有采集线程
  //重新排列业务池
  collect_pool.clear();
  for (auto brd : boards_) {
    brd->Deleted = false;
    auto iec61850board = std::static_pointer_cast<IEC61850Board>(brd);
    // par.first == "reader" ||
    for (auto& par : iec61850board->model->businessPool) {
      if (par.first == "reader" || par.first == "reportPool" ||
          par.first == "filecontrollor") {
        collect_pool.push_back(par.second);
      }
    }
  }

  if (boards_.size() <= 0) return 0;
  int threadnum = 1;
  //每10个业务分配1个线程，最后不足10个的再分配一个
  if (collect_pool.size() % 5 > 0) {
    threadnum = collect_pool.size() / 5 + 1;
  } else {
    threadnum = collect_pool.size() / 5;
  }
  if (threadnum < 1 || threadnum > 64) {
    threadnum = 1;
  }
  iec61850_scheduler_->Concurrency(threadnum);

  return 0;
}