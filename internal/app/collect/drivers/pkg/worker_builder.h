
#pragma once

#include "worker.h"

class IWorkerBuilder
{
public:
    virtual std::shared_ptr<IWorker> BuildWorker(std::string params);
};