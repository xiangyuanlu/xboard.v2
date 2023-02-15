
#include "iec104_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <iostream>

#include "iec104/iec104board.h"
#include "log/log.h"
#include "util/util.h"

Iec104Agent::Iec104Agent(const BoardInfo& info) : AbstractAgent(info) {
  Info("Iec104Agent Start ... ");
  // limit_interval = 1000;
  // trapThread_ = std::thread(&Iec104Agent::StartTrap, this, (""));
}

Iec104Agent::~Iec104Agent() {
  Info("~Iec104Agent Start ...");
  // if (trapThread_.joinable()) {
  //   trapThread_.join();
  // }
}

int Iec104Agent::DelBoard(std::string resource_id) {
  Info("DelBoard Start ... {}", resource_id);
  std::lock_guard<std::mutex> lock(mtx_boards_);

  auto brd = boards_by_id_.find(resource_id);
  if (brd != boards_by_id_.end()) {
    // if (trapThread_.joinable()) {
    //   trapThread_.join();
    // }

    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }
  IEC104board::Instance()->DeleteModel(resource_id);

  return 0;
}

// 新建板卡的时候被调用，把板卡信息添加到agent上
int Iec104Agent::AddBoard(std::shared_ptr<Board> board) {
  Info("AddBoard Start ... ");
  /* 读board的信息 */
  std::lock_guard<std::mutex> lock(mtx_boards_);

  // limit_interval = board->board_info_->limit_interval;  //设置采集间隔

  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;

  board->status_.StartCollect();

  //  Reset();
  return 0;
}
