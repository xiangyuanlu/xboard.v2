
#pragma once

#include <board.h>

#pragma once

#include "abstract_agent.h"

class AgentBuilder {
  private:
  AgentBuilder();
  ~AgentBuilder();

  AgentBuilder(const AgentBuilder &) = delete;
  AgentBuilder &operator=(const AgentBuilder &) = delete;

  public:
  static AgentBuilder &Instance() {
    static AgentBuilder builder_;
    return builder_;
  }

  template <typename agentType>
  std::shared_ptr<AbstractAgent> BuildAgent(BoardInfo &info) {
    return std::make_shared<agentType>(info.transfer_param);
  }
};
AgentBuilder::AgentBuilder() {}

AgentBuilder::~AgentBuilder() {}