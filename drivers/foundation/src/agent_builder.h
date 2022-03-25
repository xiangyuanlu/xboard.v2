
#pragma once

#include <board.h>

#include "abstract_agent.h"
class IAgentBuilder {
 public:
  IAgentBuilder(){};

  virtual ~IAgentBuilder(){};

  virtual std::shared_ptr<IAgent> BuildAgent(BoardInfo& info) = 0;
};