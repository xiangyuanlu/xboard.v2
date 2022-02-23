#include "santak_agent_builder.h"

#include "santak_agent.h"

std::shared_ptr<IAgent> SantakAgentBuilder::BuildAgent(std::string params) {
  return std::make_shared<SantakAgent>(params);
}