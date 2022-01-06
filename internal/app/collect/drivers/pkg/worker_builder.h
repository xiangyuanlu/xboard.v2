
#pragma once

#include "worker.h"

class IWorkerBuilder
{
public:
    IWorkerBuilder(){};

    virtual ~IWorkerBuilder(){};

    virtual std::shared_ptr<IWorker> BuildWorker(std::string params) = 0;
};