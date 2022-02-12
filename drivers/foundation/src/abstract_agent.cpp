#include "abstract_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>

#include <string_view>

#include "scheduler_worker.h"
#include "util/util.h"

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
  params_ = absl::StrSplit(params, absl::ByAnyChar(";="));
  worker_ = std::make_shared<SchedulerWorker>(*this);
}

int AbstractAgent::Start() { return 0; }

int AbstractAgent::Stop() { return 0; }

int AbstractAgent::AddBoard(shared_ptr<Board> board) {
  //新加入的Board里面的Transfer参数concurrency或则baudrate可能会变更，
  //所以要删除所有的Transfer,重新建立一次

  std::string transParam = board->board_info_->transfer_param;
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(transParam, absl::ByAnyChar(";="));

  std::lock_guard<std::mutex> lock(mtx_boards_);

  int concurrency = 1;

  if (auto kv = paramKV.find("concurrency"); kv != paramKV.end()) {
    if (absl::SimpleAtoi(kv->second, &concurrency) == false) {
      concurrency = 1;
    }
    if (concurrency < 0 || concurrency > 64) {
      concurrency = 1;
    }
  }

  transfers_ = std::make_shared<std::list<std::shared_ptr<xbrother::transfer::ITransfer>>>();

  for (int i = 0; i < concurrency; i++) {
    auto transPtr = xbrother::transfer::CreateTransfer(transParam.c_str());

    std::shared_ptr<xbrother::transfer::ITransfer> transShare(transPtr, [](xbrother::transfer::ITransfer* trans) { xbrother::transfer::Destory(trans); });

    transfers_->push_back(transShare);
  }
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

// TODO: 这个地方需要优化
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

std::shared_ptr<SchedContext> AbstractAgent::GetSchedContext() { return nullptr; }
