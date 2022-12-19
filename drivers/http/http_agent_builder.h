#pragma once
#include "agent_builder.h"

class HttpAgentBuilder : public IAgentBuilder {
 public:
  std::shared_ptr<IAgent> BuildAgent(BoardInfo& info) override;
};