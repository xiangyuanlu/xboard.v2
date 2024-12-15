#include "abstract_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>

#include <string_view>

#include "./util/io_utils.h"
#include "log/log.h"
#include "scheduler_worker.h"
using namespace std;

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
    idProtocol_[board->board_info_->resource_id] =
        board->board_info_->transfer_param;
  }
  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  if (threadNum > 0 && threadNum <= 1000) threadNum_ = threadNum;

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
    idProtocol_[board->board_info_->resource_id] =
        board->board_info_->transfer_param;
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
  if (threadNum > 0 && threadNum <= 1000) threadNum_ = threadNum;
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
  //及时释放
  std::string transfer;
  std::string comName;
  std::map<std::string_view, std::string_view> KVMap;
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    KVMap = absl::StrSplit(idProtocol_[resource_id], absl::ByAnyChar(";="));
    transfer = KVMap["transfer"];
    if (transfer == "ComTransfer") {
      if (KVMap["com"] == "/dev/ttyO1") {
        comName = "COM1";
      } else if (KVMap["com"] == "/dev/ttyO2") {
        comName = "COM2";
      } else if (KVMap["com"] == "/dev/ttyO3") {
        comName = "COM3";
      } else if (KVMap["com"] == "/dev/ttyO4") {
        comName = "COM4";
      }
    }
    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
    idProtocol_.erase(resource_id);
  }

  Reset();
  if (transfer == "ComTransfer") {
    int retry = 100;
    int ret = -1;
    while (retry > 0 && ret < 0) {
      --retry;
      ret = IOUtils::SetIO(alarmLed[comName], 0);
      Info("delboard ret {}", ret);
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    retry = 100;
    while (retry > 0) {
      --retry;
      auto [ret1, val1] = IOUtils::GetIO(alarmLed["alarm"]);
      if (ret1 < 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        continue;
      }
      if (ret1 == 0 && val1 != 0) {
        bool anyAlarm = false;
        bool anyFail = false;
        for (auto& it : ledValue) {
          auto [ret2, value2] = IOUtils::GetIO(it.first);
          if (ret2 == 0 && value2 == 1) {
            anyAlarm = true;
            break;
          } else if (ret2 < 0) {
            anyFail = true;
            break;
          }
        }
        for (auto& it : alarmLed) {
          if (it.first == "alarm" || it.first == comName) {
            continue;
          }
          auto [ret2, value2] = IOUtils::GetIO(it.second);
          if (ret2 == 0 && value2 == 1) {
            anyAlarm = true;
            break;
          } else if (ret2 < 0) {
            anyFail = true;
            break;
          }
        }
        if (!anyAlarm && !anyFail) {
          if (IOUtils::SetIO(alarmLed["alarm"], 0) == 0) {
            break;
          } else {
            continue;
          }
        } else if (!anyAlarm && anyFail) {
          continue;
        } else if (anyAlarm && anyFail) {
          continue;
        } else if (anyAlarm && !anyFail) {
          break;
        }
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
  }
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

void AbstractAgent::SetCommandExecutor(std::shared_ptr<CommandExecutor> cmdExe) { executor_ = cmdExe; }
// TODO: 这个地方需要优化
int AbstractAgent::UpdateBoard(shared_ptr<Board> board) {
  {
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
  worker_->Concurrency(0);  //停止所有采集线程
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

  worker_->Concurrency(threadNum_);
  return 0;
}
