#include "board_manager.h"

#include "agent_manager.h"
#include "board_builder.h"
#include "spot_value_manager.h"
#include "template_manager.h"
using namespace std;

BoardManager::BoardManager() { boardbuilder_ = std::make_shared<BoardBuilder>(); }

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(const BoardInfo &boardInfo) {
  BoardInfo info = boardInfo;
  if (boardbuilder_ == nullptr) {
    return AGENT_ERROR;
  }
  auto board = boardbuilder_->Build(info);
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
  AgentManager::Instance().AddBoard(board);  //这个地方是个很耗时的操作
  return SUCCESS_X;
}

template <typename CmdExe>
int BoardManager::AddBoard(const BoardInfo &boardInfo) {
  BoardInfo info = boardInfo;
  if (boardbuilder_ == nullptr) {
    return AGENT_ERROR;
  }

  auto board = boardbuilder_->Build(info);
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
  AgentManager::Instance().AddBoard<CmdExe>(board);  //这个地方是个很耗时的操作
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_board_);

  auto iter = boards_.find(resource_id);
  if (iter != boards_.end()) {
    boards_.erase(iter);
  }
  SpotValueManager::Instance().RemoveValue(resource_id);
  AgentManager::Instance().DeleteBoard(resource_id);  //这个地方是个很耗时的操作
  return SUCCESS_X;
}

int BoardManager::UpdateBoard(BoardInfo &boardInfo) {
  DeleteBoard(boardInfo.resource_id);
  AddBoard(boardInfo);
  return SUCCESS_X;
}

int BoardManager::UpdateTemplate(const std::string &boardType) {
  std::vector<std::shared_ptr<BoardInfo>> brdInfos;
  {
    std::lock_guard<std::mutex> lock(mtx_board_);

    for (auto &kv : boards_) {
      if (kv.second->board_info_->board_type == boardType) {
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

shared_ptr<Board> BoardManager::GetBoard(const std::string &resource_id) {
  std::lock_guard<std::mutex> lock(mtx_board_);
  auto iter = boards_.find(resource_id);
  if (iter != boards_.end()) {
    return iter->second;
  }
  return nullptr;
}

void BoardManager::GetAllBoard(std::vector<std::shared_ptr<Board>> &boards) {
  std::lock_guard<std::mutex> lock(mtx_board_);
  for (auto board : boards_) {
    boards.push_back(board.second);
  }
}
