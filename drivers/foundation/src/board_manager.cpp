#include "board_manager.h"

#include "agent_manager.h"
#include "board_builder.h"
#include "spot_value_manager.h"

using namespace std;

BoardManager::BoardManager() {
  trdBrdCrud_ = std::thread([this] { this->BoardCRUD(); });
}

BoardManager::~BoardManager() {
  disposed_ = true;
  if (trdBrdCrud_.joinable()) {
    trdBrdCrud_.joinable();
  }
}

int BoardManager::AddBoard(const BoardInfo &boardInfo) {
  // 创建xboard baseInfo
  std::lock_guard<std::mutex> lock(mtxBoardCrud_);
  boardCRUDList_.push_back(boardInfo);
  return SUCCESS_X;
}

int BoardManager::DeleteBoard(string resource_id) {
  std::lock_guard<std::mutex> lock(mtxBoardCrud_);

  bool match = false;
  boardCRUDList_.remove_if([&](const BoardInfo &info) {
    if (info.resource_id == resource_id) {
      match = true;
      return true;
    }

    return false;
  });

  if (!match) {
    BoardInfo infoX;
    infoX.resource_id = "x" + resource_id;
    boardCRUDList_.push_back(infoX);
  }
  return SUCCESS_X;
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

void BoardManager::BoardCRUD() {
  int prevListSize = 0;
  while (!disposed_) {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    std::vector<BoardInfo> brdList;

    int opMode = -1;  // 0 添加设备 ，1删除设备
    {
      std::lock_guard<std::mutex> lock(mtxBoardCrud_);

      int size = boardCRUDList_.size();
      if (size != prevListSize) {  //队列在500ms有变化，在等等，攒够一点
        prevListSize = size;
        continue;
      }

      while (size > 0) {
        auto &brdInfo = boardCRUDList_.front();

        if (brdInfo.resource_id[0] == 'x') {  // resource_id 第一个字符为x代表删除此设备
          if (opMode >= 0 && (opMode != 1)) {
            break;
          }
          opMode = 1;
          std::string resId = std::string(brdInfo.resource_id.c_str() + 1);
          brdInfo.resource_id = std::move(resId);
          brdList.emplace_back(brdInfo);
          boardCRUDList_.pop_front();
        } else {  //添加设备
          if (opMode >= 0 && (opMode != 0)) {
            break;
          }
          opMode = 0;

          brdList.emplace_back(brdInfo);
          boardCRUDList_.pop_front();
        }
        size--;
      }
    }
    if (brdList.size() < 1) continue;

    if (opMode == 0) {  //开始批量添加设备

      for (int i = 0; i < brdList.size(); i++) {
        auto boardInfo = brdList[i];
        auto board = boardbuilder_.Build(boardInfo);
        std::lock_guard<std::mutex> lock(mtx_board_);
        boards_[boardInfo.resource_id] = board;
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
      }

    } else if (opMode == 1) {  //批量删除设备

      for (int i = 0; i < brdList.size(); i++) {
        auto boardInfo = brdList[i];
        std::lock_guard<std::mutex> lock(mtx_board_);
        auto iter = boards_.find(boardInfo.resource_id);
        if (iter != boards_.end()) {
          boards_.erase(iter);
        }
        AgentManager::Instance().DeleteBoard(boardInfo.resource_id);  //这个地方是个很耗时的操作
      }
    }
  }
}
