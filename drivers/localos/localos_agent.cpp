
#include "localos_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <iostream>

#include "log/log.h"
#include "protocol/localosboard.h"
#include "util/util.h"

LocalOSAgent::LocalOSAgent(const BoardInfo& info) : AbstractAgent(info) {
  Info("LocalOSAgent Start ... ");
}

LocalOSAgent::~LocalOSAgent() { Info("~LocalOSAgent Start ..."); }

int LocalOSAgent::DelBoard(std::string resource_id) {
  Info("DelBoard Start ... {}", resource_id);
  std::lock_guard<std::mutex> lock(mtx_boards_);

  auto brd = boards_by_id_.find(resource_id);
  if (brd != boards_by_id_.end()) {
    LocalOSBoard::Instance()->StopThread();

    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }
  Info("DelBoard end ... {}", resource_id);
  return 0;
}

// 新建板卡的时候被调用，把板卡信息添加到agent上
int LocalOSAgent::AddBoard(std::shared_ptr<Board> board) {
  Info("AddBoard Start ... ");
  /* 读board的信息 */
  std::lock_guard<std::mutex> lock(mtx_boards_);

  // limit_interval = board->board_info_->limit_interval;  //设置采集间隔

  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;

  board->status_.StartCollect();
  LocalOSBoard::Instance()->StartThread();
  Info("AddBoard end ... ");
  return 0;
}

int LocalOSAgent::InitAddBoard(std::shared_ptr<Board> board) {
  Info("InitAddBoard Start ... ");
  /* 读board的信息 */
  std::lock_guard<std::mutex> lock(mtx_boards_);

  // limit_interval = board->board_info_->limit_interval;  //设置采集间隔

  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;
  return 0;
}
int LocalOSAgent::StartCollectAfterInit() {
  if (isInit_) {
    return 0;
  }
  std::lock_guard<std::mutex> lock(mtx_boards_);
  for (auto& board : boards_) {
    board->status_.StartCollect();
  }
  LocalOSBoard::Instance()->StartThread();
  isInit_ = true;
  return 0;
}