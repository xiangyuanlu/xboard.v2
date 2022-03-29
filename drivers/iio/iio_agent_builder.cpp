#include "iio_agent_builder.h"

#include "iio_agent.h"

std::shared_ptr<IAgent> IIOAgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<IIOAgent>(info.transfer_param);
}