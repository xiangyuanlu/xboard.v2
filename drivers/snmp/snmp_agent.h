

#pragma once

#include "abstract_agent.h"
#include "scheduler_worker.h"

class SnmpAgent : public AbstractAgent {
  public:
  SnmpAgent(const std::string& params);
  ~SnmpAgent();
  // void StartTrap();

  private:
  std::thread trapThread_;
  //  map<ip + port, resource_id>;
};