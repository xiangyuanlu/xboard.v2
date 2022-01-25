#include "board_manager.h"

#include "board_builder.h"

using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(const BoardInfo &boardInfo) {
  // 创建xboard baseInfo
  BoardInfo tempInfo = boardInfo;
  auto board = boardbuilder_.Build(tempInfo);
  std::lock_guard<std::mutex> lock(mtx_board_);
  boards_[boardInfo.resource_id] = board;
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_board_);
  auto iter = boards_.find(resource_id);
  if (iter != boards_.end()) {
    boards_.erase(iter);
  }
  return 0;
}

int BoardManager::UpdateBoard(BoardInfo &boardInfo) {
  DeleteBoard(boardInfo.resource_id);
  AddBoard(boardInfo);
  return 0;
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
