#include "board_manager.h"

#include "board_builder.h"

using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(BoardInfo &boardInfo)
{
  // 创建xboard baseInfo
  auto board = boardbuilder_.Build(boardInfo);

  boards_[boardInfo.resource_id] = board;
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) { return 0; }

int BoardManager::UpdateBoard(BoardInfo &boardInfo) { return 0; }

// std::shared_ptr<BoardInfo> BoardManager::GetBoard(const std::string &resource_id) { return nullptr; }

// void BoardManager::GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boards) {}
