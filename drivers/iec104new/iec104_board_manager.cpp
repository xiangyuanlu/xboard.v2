#include "iec104_board_manager.h"

#include "agent_manager.h"
#include "iec104_board_builder.h"
#include "spot_value_manager.h"
#include "template_manager.h"

using namespace std;

IEC104BoardManager::IEC104BoardManager() {}

IEC104BoardManager::~IEC104BoardManager() {}

int IEC104BoardManager::AddBoard(const BoardInfo &boardInfo, std::shared_ptr<Board> &board) {
  BoardInfo info = boardInfo;

  board = IEC104BoardBuilder::Instance().Build(info);
  if (board == nullptr) return -1;
  {
    std::lock_guard<std::mutex> lock(mtx_board_);
    boards_[boardInfo.resource_id] = board;
  }
  if (boardInfo.is_collect) {
    board->status_.StartCollect();
  } else {
    board->status_.StopCollet();
  }
  SpotValue boardVal;
  boardVal.resource_id = boardInfo.resource_id;
  boardVal.status = XbrotherStatus::UnKown;
  boardVal.value = "";
  boardVal.timestamp = std::time(nullptr);
  std::vector<SpotValue> valList;
  SpotValueManager::Instance().AddValue(boardVal, valList);
  return SUCCESS_X;
}

int IEC104BoardManager::DeleteBoard(string resource_id) {
  {
    std::lock_guard<std::mutex> lock(mtx_board_);

    auto iter = boards_.find(resource_id);
    if (iter != boards_.end()) {
      boards_.erase(iter);
    }
  }
  SpotValueManager::Instance().RemoveValue(resource_id);
  AgentManager::Instance().DeleteBoard(resource_id);  //这个地方是个很耗时的操作
  return SUCCESS_X;
}

int IEC104BoardManager::UpdateBoard(const BoardInfo &boardInfo) {
  BoardInfo info = boardInfo;
  
  // 先构建新的 Board 对象
  std::shared_ptr<Board> board = IEC104BoardBuilder::Instance().Build(info);
  if (board == nullptr) return -1;
  
  // 在锁保护下原子性地替换 boards_ map 中的条目
  std::shared_ptr<Board> oldBoard;
  {
    std::lock_guard<std::mutex> lock(mtx_board_);
    auto iter = boards_.find(boardInfo.resource_id);
    if (iter != boards_.end()) {
      oldBoard = iter->second;
    }
    boards_[boardInfo.resource_id] = board;
  }
  
  // 设置采集状态
  if (boardInfo.is_collect) {
    board->status_.StartCollect();
  } else {
    board->status_.StopCollet();
  }
  
  // 释放锁后调用外部方法
  SpotValue boardVal;
  boardVal.resource_id = boardInfo.resource_id;
  boardVal.status = XbrotherStatus::UnKown;
  boardVal.value = "";
  boardVal.timestamp = std::time(nullptr);
  std::vector<SpotValue> valList;
  SpotValueManager::Instance().AddValue(boardVal, valList);
  AgentManager::Instance().UpdateBoard(board);
  
  return SUCCESS_X;
}

int IEC104BoardManager::UpdateTemplate(const std::string &boardType) {
  std::vector<std::shared_ptr<BoardInfo>> brdInfos;
  {
    std::lock_guard<std::mutex> lock(mtx_board_);

    for (auto &kv : boards_) {
      if (kv.second->board_info_->board_type == boardType) {
        if (kv.second->status_.Value() == XbrotherStatus::StopCollect) {
          kv.second->board_info_->is_collect = 0;
        } else {
          kv.second->board_info_->is_collect = 1;
        }
        brdInfos.push_back(kv.second->board_info_);
      }
    }
  }
  TemplateManager::Instance().RemoveTemmplate(boardType);
  for (auto &info : brdInfos) {
    UpdateBoard(*info);
  }

  return SUCCESS_X;
}

shared_ptr<Board> IEC104BoardManager::GetBoard(
    const std::string &resource_id) {
  std::lock_guard<std::mutex> lock(mtx_board_);
  auto iter = boards_.find(resource_id);
  if (iter != boards_.end()) {
    return iter->second;
  }
  return nullptr;
}

void IEC104BoardManager::GetAllBoard(
    std::vector<std::shared_ptr<Board>> &boards) {
  std::lock_guard<std::mutex> lock(mtx_board_);
  for (auto board : boards_) {
    boards.push_back(board.second);
  }
}
