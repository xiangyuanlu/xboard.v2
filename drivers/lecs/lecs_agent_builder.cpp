#include "lecs_agent_builder.h"

#include "lecs_agent.h"

std::shared_ptr<IAgent> LecsAgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<LecsAgent>(info.transfer_param);
}