#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class LocalOSAgent : public AbstractAgent {
 public:
  LocalOSAgent(const BoardInfo& info);
  ~LocalOSAgent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;

 private:
  std::mutex mu;
};