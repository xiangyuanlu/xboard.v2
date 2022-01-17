#pragma once
#include "../pkg/agent_builder.h"

class LecsAgentBuilder : public IAgentBuilder {
  public:
  std::shared_ptr<IAgent> BuildAgent(std::string params) override;
};