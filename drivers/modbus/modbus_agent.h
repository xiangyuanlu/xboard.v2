#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class ModbusAgent : public AbstractAgent {
 public:
  ModbusAgent(const std::string& params);
  ~ModbusAgent();

 private:
};