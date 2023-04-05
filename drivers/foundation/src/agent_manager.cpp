#include "agent_manager.h"

#include "agent_builder.h"
#include "log/log.h"

using namespace std;

AgentManager::AgentManager() {}

AgentManager::~AgentManager() {}
template <typename AgentType, typename CmdExe>
int AgentManager::AddBoard(std::shared_ptr<Board> board) {
  if (board == nullptr) {
    Error("AddBoard failed, board is null.");
    return -1;
  }

  if (board->board_info_->resource_id == "END") {
    Error("1111111111");
    for (auto &agent : agents_) {
      agent->AddBoard(board);
    }
    return 0;
  }

  // 判断是新建agent还是添加到已有agent中(遍歷agent 的 match 方法)
  string transfer_param = board->board_info_->transfer_param;

  for (auto &agent : agents_) {
    if (agent->Match(transfer_param) == 0) {
      agent->AddBoard(board);
      return 0;
    }
  }
  //未匹配到的話則通过agent_builder_ 创建agent
  auto agent = AgentBuilder::Instance().BuildAgent<AgentType>(*board->board_info_);
  agent->SetCommandExecutor(std::make_shared<CmdExe>());
  //到对应的agent添加board
  agent->AddBoard(board);
  agent->Start();
  agents_.push_back(agent);
  //
  return 0;
}
template <typename AgentType>
int AgentManager::AddBoard(std::shared_ptr<Board> board) {
  if (board == nullptr) {
    Error("AddBoard failed, board is null.");
    return -1;
  }

  if (board->board_info_->resource_id == "END") {
    Info("Reset Board Signal receive!");
    for (auto &agent : agents_) {
      agent->AddBoard(board);
    }
    return 0;
  }
  // 判断是新建agent还是添加到已有agent中(遍歷agent 的 match 方法)
  string transfer_param = board->board_info_->transfer_param;

  for (auto &agent : agents_) {
    if (agent->Match(transfer_param) == 0) {
      agent->AddBoard(board);
      return 0;
    }
  }
  //未匹配到的話則通过agent_builder_ 创建agent
  auto agent = AgentBuilder::Instance().BuildAgent<AgentType>(*board->board_info_);
  //到对应的agent添加board
  agent->AddBoard(board);
  agent->Start();
  agents_.push_back(agent);
  //
  return 0;
}

int AgentManager::DeleteBoard(string resource_id) {
  for (auto &agent : agents_) {
    agent->DelBoard(resource_id);
  }
  return 0;
}

int AgentManager::UpdateBoard(shared_ptr<Board> board) {
  for (auto &agent : agents_) {
    if (agent->Match(board->board_info_->transfer_param) == 0) {
      agent->UpdateBoard(board);
      return 0;
    }
  }
  return 0;
}

void AgentManager::StopAll() {
  for (auto &agent : agents_) {
    agent->Stop();
  }
}
