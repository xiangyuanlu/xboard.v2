#include "agent_manager.h"

#include <iostream>

#include "log/log.h"

using namespace std;

AgentManager::AgentManager() {}

AgentManager::~AgentManager() {}

int AgentManager::AddBoard(std::shared_ptr<Board> board) {
  if (board == nullptr) {
    Errorf("AddBoard failed, board is null.");
    return -1;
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
  auto agent = agent_builder_->BuildAgent(*board->board_info_);
  //到对应的agent添加board
  agent->AddBoard(board);
  agent->Start();
  agents_.push_back(agent);
  //
  return 0;
}

template <typename CmdExe>
int AgentManager::AddBoard(std::shared_ptr<Board> board) {
    if (board == nullptr) {
        Errorf("AddBoard failed, board is null.");
        return -1;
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
    auto agent = std::make_shared<AbstractAgent>(board->board_info_->transfer_param);
    agent->SetCommandExecutor(std::make_shared<CmdExe>());

    //到对应的agent添加board
    agent->AddBoard(board);
    agent->Start();
    agents_.push_back(agent);
}

int AgentManager::DeleteBoard(string resource_id) {
  for (auto &agent : agents_) {
    agent->DelBoard(resource_id);
  }
  return 0;
}

int AgentManager::UpdateBoard(shared_ptr<Board> board) {
  for (auto &agent : agents_) {
    agent->UpdateBoard(board);
  }
  return 0;
}

void AgentManager::StopAll() {
  for (auto &agent : agents_) {
    agent->Stop();
  }
}

void AgentManager::SetAgentBuilder(std::shared_ptr<IAgentBuilder> builder) { agent_builder_ = builder; }