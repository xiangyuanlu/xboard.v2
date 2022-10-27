#include "agent_builder.h"
AgentBuilder::AgentBuilder() {}

AgentBuilder::~AgentBuilder() {}
template <typename agentType>
std::shared_ptr<AbstractAgent> AgentBuilder::BuildAgent(BoardInfo &info) {
  return std::make_shared<agentType>(info);
}