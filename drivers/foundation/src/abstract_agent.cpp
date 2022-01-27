#include "abstract_agent.h"

#include <absl/strings/str_split.h>

#include <string_view>

#include "scheduler_worker.h"
#include "util/util.h"

using namespace std;

AbstractAgent::AbstractAgent(const std::string& params) : param_agent_(params) {}

int AbstractAgent::Start() {
  //根据参数创建transfer以及对于的采集线程(collect对象)
  auto worker = make_shared<SchedulerWorker>(param_agent_);  //
  workers_.push_back(worker);
  return 0;
}

int AbstractAgent::Stop() { return 0; }

int AbstractAgent::AddBoard(shared_ptr<Board> board) {
  std::lock_guard<std::mutex> lock(mtx_boards_);
  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;
  return 0;
}

int AbstractAgent::DelBoard(string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_boards_);
  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    brd->second->Deleted = true;
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }

  return 0;
}

int AbstractAgent::UpdateBoard(shared_ptr<Board> board) {
  DelBoard(board->board_info_->resource_id);
  AddBoard(board);
  return 0;
}

int AbstractAgent::Match(string params) {
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));

  auto transfer = paramKV["transfer"];

  if (transfer == "ComTransfer") {
    if (paramKV["com"] != params_["com"]) {
      return -1;
    }

  } else if ((transfer == "TcpTransfer") || (transfer == "UdpTransfer")) {
    if (paramKV["ip"] != params_["ip"] || (paramKV["port"] != params_["port"])) {
      return -1;
    }
  }

  return 0;
}

std::shared_ptr<Board> AbstractAgent::PopBoard() {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (boards_.size() <= 0) return nullptr;

  auto front_board = boards_.front();
  boards_.pop_front();

  return front_board;
}

int AbstractAgent::PushBoard(std::shared_ptr<Board> brd) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (brd->Deleted == false) {
    boards_.push_back(brd);
  }
  return 0;
}