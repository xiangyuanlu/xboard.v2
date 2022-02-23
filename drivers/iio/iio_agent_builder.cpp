#include "iio_agent_builder.h"

#include "iio_agent.h"

std::shared_ptr<IAgent> IIOAgentBuilder::BuildAgent(std::string params) { return std::make_shared<IIOAgent>(params); }