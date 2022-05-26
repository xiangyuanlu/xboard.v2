#pragma once
#include "agent_builder.h"
#include "blob_info.h"

class IEC61850AgentBuilder : public IAgentBuilder {
  public:
  std::shared_ptr<IAgent> BuildAgent(BoardInfo& info) override;
  std::shared_ptr<IBlobPusher> iblobpusher;
};