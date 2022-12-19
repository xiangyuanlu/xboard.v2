#pragma once
#include <list>

#include "abstract_agent.h"
#include "agent_builder.h"
#include "board.h"

class AgentManager {
  private:
  AgentManager();

  ~AgentManager();

  AgentManager(const AgentManager &) = delete;

  AgentManager &operator=(const AgentManager &) = delete;

  public:
  static AgentManager &Instance() {
    static AgentManager mgr;
    return mgr;
  }

  int AddBoard(std::shared_ptr<Board> board);

  template <typename CmdExe>
  int AddBoard(std::shared_ptr<Board> board);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(std::shared_ptr<Board> board);

  void SetAgentBuilder(std::shared_ptr<IAgentBuilder> builder);

  // std::list<std::shared_ptr<IAgent>> GetAgent(std::string params);

  // int CreateAgent(std::string params);

  void StopAll();

  private:
  std::shared_ptr<IAgentBuilder> agent_builder_ = nullptr;

  std::list<std::shared_ptr<IAgent>> agents_;  // TODO: add lock
};