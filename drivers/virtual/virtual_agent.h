

#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class VirtualAgent : public AbstractAgent {
 public:
  VirtualAgent(const std::string& params);
  ~VirtualAgent();

 private:
};