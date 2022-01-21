#pragma once
#include "agent.h"
#include "scheduler_worker.h"

class ModbusAgent : public Agent
{
public:
    ModbusAgent();
    ModbusAgent(std::string params);

    ~ModbusAgent();

    int Match(std::string params) override;

    std::list<std::shared_ptr<CollectWorker>> workers_;
};