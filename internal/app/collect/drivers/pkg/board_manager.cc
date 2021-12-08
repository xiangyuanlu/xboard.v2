#include "board_manager.h"

#include "board_build.h"

using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}

int BoardManager::AddBoard(shared_ptr<BoardInfo> boardInfo) {
  //加载驱动点表，创建测点设备信息等

  // build board, base info
  BoardBuilder::Build(boardInfo);

  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) {}

int BoardManager::UpdateBoard(shared_ptr<BoardInfo> boardInfo) {}

std::shared_ptr<BoardInfo> BoardManager::GetBoard(
    const std::string &resource_id) {}

void BoardManager::GetAllBoard(
    std::vector<std::shared_ptr<BoardInfo>> &boards) {}
