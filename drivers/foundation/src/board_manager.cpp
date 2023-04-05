
#include "board_manager.h"

#include "agent_manager.h"
#include "board_builder.h"
#include "log/log.h"
#include "spot_value_manager.h"
#include "template_manager.h"
using namespace std;

BoardManager::BoardManager() {}

BoardManager::~BoardManager() {}
template <typename CmdBuilder>
int BoardManager::AddBoard(const BoardInfo &boardInfo, std::shared_ptr<Board> &board) {
  if (boardInfo.resource_id == "END") {
    Error("1111111111");
    board = std::make_shared<Board>();
    board->board_info_ = std::make_shared<BoardInfo>(boardInfo);
    return SUCCESS_X;
  }

  BoardInfo info = boardInfo;
  board = BoardBuilder::Instance().Build<CmdBuilder>(info);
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
template <typename CmdBuilder>
int BoardManager::UpdateBoard(const BoardInfo &boardInfo) {
  std::shared_ptr<Board> board;
  DeleteBoard(boardInfo.resource_id);
  AddBoard<CmdBuilder>(boardInfo, board);
  AgentManager::Instance().UpdateBoard(board);
  return SUCCESS_X;
}
template <typename CmdBuilder>
int BoardManager::UpdateTemplate(const std::string &boardType) {
  std::vector<std::shared_ptr<BoardInfo>> brdInfos;
  {
    std::lock_guard<std::mutex> lock(mtx_board_);

    for (auto &kv : boards_) {
      if (kv.second->board_info_->board_type == boardType) {
        //更新点表时update设备的采集状态🕐当前设备状态为准，不是以boardinfo中的is_collect字段，否则可能出现不同步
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
    UpdateBoard<CmdBuilder>(*info);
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
