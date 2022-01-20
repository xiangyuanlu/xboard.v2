
#pragma once

#include "abstract_agent.h"

class IAgentBuilder
{
public:
    IAgentBuilder(){};

    virtual ~IAgentBuilder(){};

    virtual std::shared_ptr<IAgent> BuildAgent(std::string params) = 0;
};