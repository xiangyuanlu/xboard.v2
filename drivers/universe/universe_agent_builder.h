#pragma once
#include "agent_builder.h"

class UniverseAgentBuilder : public IAgentBuilder {
 public:
  std::shared_ptr<IAgent> BuildAgent(std::string params) override;
};