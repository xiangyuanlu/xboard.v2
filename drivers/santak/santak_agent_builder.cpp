#include "santak_agent_builder.h"

#include "santak_agent.h"

std::shared_ptr<IAgent> SantakAgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<SantakAgent>(info.transfer_param);
}