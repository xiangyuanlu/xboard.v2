#pragma once
#include "agent_builder.h"

class ModbusAgentBuilder : public IAgentBuilder {
 public:
  std::shared_ptr<IAgent> BuildAgent(BoardInfo& info) override;
};