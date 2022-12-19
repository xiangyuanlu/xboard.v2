#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class HttpAgent : public AbstractAgent {
 public:
  HttpAgent(const std::string& params);
  ~HttpAgent();

 private:
};