#include "abstract_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>

#include <string_view>

#include "log/log.h"
#include "scheduler_worker.h"

using namespace std;

int AbstractAgent::AdjustThreadNum(const std::shared_ptr<Board>&,
                                   int thread_num) const {
  return thread_num;
}

AbstractAgent::AbstractAgent(const BoardInfo& info) {
  paramLine_ = info.transfer_param;
  params_ = absl::StrSplit(paramLine_, absl::ByAnyChar(";="));
  worker_ = std::make_shared<SchedulerWorker>(*this);
  threadNum_ = 1;
  isInit_ = false;
}

int AbstractAgent::Start() { return 0; }

int AbstractAgent::Stop() { return 0; }

int AbstractAgent::AddBoard(shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    paramLine_ = board->board_info_->transfer_param;
    board->agent_ = weak_from_this();

    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }
  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  threadNum = AdjustThreadNum(board, threadNum);
  if (threadNum <= 1000) thread_num_.push_back(threadNum);
  auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
  if (max_it != thread_num_.end()) {
    threadNum_ = *max_it;
  }
  Info("thread num is {}", threadNum_);

  Reset();
  return 0;
}

int AbstractAgent::InitAddBoard(std::shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    paramLine_ = board->board_info_->transfer_param;
    board->agent_ = weak_from_this();

    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }
  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  threadNum = AdjustThreadNum(board, threadNum);
  if (threadNum <= 1000) thread_num_.push_back(threadNum);
  auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
  if (max_it != thread_num_.end()) {
    threadNum_ = *max_it;
  }
  Info("thread num is {}", threadNum_);
  return 0;
}
int AbstractAgent::StartCollectAfterInit() {
  if (isInit_) {
    return 0;
  }
  Reset();
  isInit_ = true;
  return 0;
}

int AbstractAgent::DelBoard(string resource_id) {
  auto brd = boards_by_id_.find(resource_id);

  if (brd == boards_by_id_.end()) return 0;
  RemoveConcurrency(brd->second);
  //及时释放
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }
  Info("syn_post_dev AbstractAgent before DelBoard res_id {}", resource_id);
  // 如果删除设备后没有其他设备了，停止所有采集线程以关闭TCP连接
  {
    if (boards_.empty()) {
      Info("No more boards in agent, stopping all threads to close TCP connections");
      worker_->Concurrency(0);  // 停止所有采集线程，transfer会被销毁，TCP连接会被关闭
      commnds_.clear();
      soe_commnds_.clear();
    } else {
      Info("exist boards in agent, reset all threads to re-organize TCP connections");
      Reset();  // 如果还有其他设备，重新组织采集线程
    }
  }
  Info("syn_post_dev AbstractAgent after DelBoard res_id {}", resource_id);

  return 0;
}

void AbstractAgent::RemoveConcurrency(std::shared_ptr<Board> board) {
  std::map<std::string_view, std::string_view> KVMap =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  int threadNum = 0;
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
    auto it = std::find(thread_num_.begin(), thread_num_.end(), threadNum);
    if (it != thread_num_.end()) {
      thread_num_.erase(it);
    }
    if (thread_num_.size() > 0) {
      auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
      if (max_it != thread_num_.end()) {
        threadNum_ = *max_it;
      }
    }
  }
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

void AbstractAgent::SetCommandExecutor(std::shared_ptr<CommandExecutor> cmdExe) { executor_ = cmdExe; }
// TODO: 这个地方需要优化
int AbstractAgent::UpdateBoard(shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    // delete board
    if (auto brd = boards_by_id_.find(board->board_info_->resource_id); brd != boards_by_id_.end()) {
      RemoveConcurrency(brd->second);
      brd->second->Deleted = true;
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }

    // add board
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
    int threadNum = 1;
    std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(
        board->board_info_->protocol_param, absl::ByAnyChar(";="));
    //选择Agent中设备参数的最大的线程数
    if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
      if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
        threadNum = 1;
      }
    }
    threadNum = AdjustThreadNum(board, threadNum);
    if (threadNum <= 1000) thread_num_.push_back(threadNum);
    auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
    if (max_it != thread_num_.end()) {
      threadNum_ = *max_it;
    }
    Info("thread num is {}", threadNum_);
  }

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
  Info("syn_post_dev AbstractAgent before Concurrency 0");
  worker_->Concurrency(0);  //停止所有采集线程
  Info("syn_post_dev AbstractAgent after Concurrency 0");

  //重新排列Command
  commnds_.clear();
  for (auto& brd : boards_) {
    brd->Deleted = false;
    for (auto cmd : brd->read_commands_) {
      commnds_.push_back(cmd);
    }
  }
  soe_commnds_.clear();
  for (auto& brd : boards_) {
    brd->Deleted = false;
    for (auto cmd : brd->soe_read_commands_) {
      soe_commnds_.push_back(cmd);
    }
  }
  if (boards_.size() <= 0) return 0;
  Info("syn_post_dev AbstractAgent before Concurrency threadNum_:{}", threadNum_);

  worker_->Concurrency(threadNum_);
  Info("syn_post_dev AbstractAgent after Concurrency threadNum_:{}, threadNum_");

  return 0;
}
