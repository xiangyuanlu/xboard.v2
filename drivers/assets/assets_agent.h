

#pragma once

#include "abstract_agent.h"
#include "scheduler_worker.h"

class AssetsAgent : public AbstractAgent {
  public:
  AssetsAgent(const BoardInfo& info);
  ~AssetsAgent();
  int Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value, std::shared_ptr<Board>& brd);

  private:
};