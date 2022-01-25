#pragma once
#include "abstract_agent.h"
#include "scheduler_worker.h"

class ModbusAgent : public AbstractAgent {
  public:
  ModbusAgent();
  ModbusAgent(const std::string& params);

  ~ModbusAgent();

  // int Start() override;

  // std::list<std::shared_ptr<SchedulerWorker>> workers_;

  private:
  std::string params_str_;
};