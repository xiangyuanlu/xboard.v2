#pragma once
#include <list>

#include "abstract_agent.h"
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

  template <typename AgentType, typename CmdExe>
  int AddBoard(std::shared_ptr<Board> board);
  template <typename AgentType>
  int AddBoard(std::shared_ptr<Board> board);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(std::shared_ptr<Board> board);

  void StopAll();

  template <typename AgentType, typename CmdExe>
  int InitAddBoard(std::shared_ptr<Board> board);
  template <typename AgentType>
  int InitAddBoard(std::shared_ptr<Board> board);

  int StartCollectAfterInit();

 private:
  std::list<std::shared_ptr<IAgent>> agents_;  // TODO: add lock
};