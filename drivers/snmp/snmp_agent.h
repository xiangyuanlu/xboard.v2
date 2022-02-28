

#pragma once

#include <unordered_map>

#include "abstract_agent.h"
#include "scheduler_worker.h"

class SnmpAgent : public AbstractAgent {
  public:
  SnmpAgent(const std::string& params);
  ~SnmpAgent();
  int AddBoard(std::shared_ptr<Board> board) override;  //

  void StartTrap(std::string params);
  int Match(std::string params) override;

  private:
  std::thread trapThread_;
  std::unordered_map<std::string, std::shared_ptr<Board>> board_map_;
  //  map<ip + port, resource_id>;
};