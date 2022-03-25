#include "virtual_agent_builder.h"

#include "virtual_agent.h"

std::shared_ptr<IAgent> VirtualAgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<VirtualAgent>(info.transfer_param);
}