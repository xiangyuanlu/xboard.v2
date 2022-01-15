#include "board_manager.h"

#include "board_builder.h"

using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(const BoardInfo &boardInfo)
{
  // 创建xboard baseInfo
  BoardInfo tempInfo = boardInfo;
  auto board = boardbuilder_.Build(tempInfo);

  boards_[boardInfo.resource_id] = board;
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) { return 0; }

int BoardManager::UpdateBoard(BoardInfo &boardInfo) { return 0; }

shared_ptr<Board> BoardManager::GetBoard(const std::string &resource_id)
{
  auto iter = boards_.find("resource_id");
  if (iter != boards_.end())
  {
    return iter->second;
  }
  return nullptr;
}

// void BoardManager::GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boards) {}
