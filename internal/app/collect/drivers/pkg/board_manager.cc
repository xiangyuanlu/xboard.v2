#include "board_manager.h"

#include "board_builder.h"

using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(shared_ptr<BoardInfo> boardInfo) {
  //加载驱动点表，创建测点设备信息等

  // 创建xboard baseInfo
  auto board = boardbuilder_.Build(boardInfo);

  boards_[boardInfo->resource_id] = board;
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) {}

int BoardManager::UpdateBoard(shared_ptr<BoardInfo> boardInfo) {}

std::shared_ptr<BoardInfo> BoardManager::GetBoard(
    const std::string &resource_id) {}

void BoardManager::GetAllBoard(
    std::vector<std::shared_ptr<BoardInfo>> &boards) {}
