#include "abstract_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>

#include <string_view>

#include "scheduler_worker.h"

using namespace std;

SchedContext::SchedContext(AbstractAgent& agent) : agent_(agent) {}
SchedContext::~SchedContext() {
  if (auto transList = transferLists_.lock(); transList != nullptr) {
    if (auto trans = transfer_.lock(); trans != nullptr) {
      std::lock_guard<std::mutex> lock(agent_.mtx_boards_);
      transList->push_back(trans);
    }
  }
}

std::shared_ptr<Board> SchedContext::GetBoard() { return board_.lock(); }
std::shared_ptr<xbrother::transfer::ITransfer> SchedContext::GetTransfer() { return transfer_.lock(); }

AbstractAgent::AbstractAgent(const std::string& params) {
  paramLine_ = params;
  params_ = absl::StrSplit(params, absl::ByAnyChar(";="));
  worker_ = std::make_shared<SchedulerWorker>(*this);
}

int AbstractAgent::Start() { return 0; }

int AbstractAgent::Stop() { return 0; }

int AbstractAgent::AddBoard(shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    board->agent_ = weak_from_this();

    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }
  Reset();
  return 0;
}

int AbstractAgent::DelBoard(string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }

  Reset();
  return 0;
}

bool AbstractAgent::HasControlCommand() {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  for (auto& brd : boards_) {
    if (brd->write_commands_.size() > 0) return true;
  }
  return false;
}
std::shared_ptr<ICommand> AbstractAgent::GetControlCommand() {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  std::shared_ptr<ICommand> cmdWr;
  for (auto& brd : boards_) {
    if (brd->write_commands_.size() > 0) {
      cmdWr = brd->write_commands_.front();
      brd->write_commands_.pop_front();
      break;
    }
  }

  return cmdWr;
}

// TODO: 这个地方需要优化
int AbstractAgent::UpdateBoard(shared_ptr<Board> board) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  // delete board
  if (auto brd = boards_by_id_.find(board->board_info_->resource_id); brd != boards_by_id_.end()) {
    brd->second->Deleted = true;
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }

  // add board
  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;

  Reset();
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

int AbstractAgent::Reset() {
  for (auto& brd : boards_) {
    brd->Deleted = true;
  }
  worker_->Concurrency(0);  //停止所有采集线程
  //重新排列Command
  commnds_.clear();
  for (auto& brd : boards_) {
    brd->Deleted = false;
    for (auto cmd : brd->read_commands_) {
      commnds_.push_back(cmd);
    }
  }
  if (boards_.size() <= 0) return 0;

  //选择第一个Board的协议参数中的concurrency_参数作为总的线程数量
  int threadNum = 1;
  auto board = boards_.front();

  std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  if (threadNum < 0 || threadNum > 64) {
    threadNum = 1;
  }
  worker_->Concurrency(threadNum);
  return 0;
}

std::shared_ptr<SchedContext> AbstractAgent::GetSchedContext() { return nullptr; }
