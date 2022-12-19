
#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class IIOAgent : public AbstractAgent {
 public:
  IIOAgent(const std::string& params);
  ~IIOAgent();

 private:
};