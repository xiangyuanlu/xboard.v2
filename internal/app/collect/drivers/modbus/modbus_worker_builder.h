#pragma once
#include "../pkg/worker_builder.h"

class ModbusWorkerBuilder : public IWorkerBuilder
{
public:
    std::shared_ptr<IWorker> BuildWorker(std::string params) override;
};