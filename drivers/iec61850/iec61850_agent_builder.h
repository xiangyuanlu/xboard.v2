#pragma once
#include <functional>

#include "agent_builder.h"
#include "blob_info.h"

class IEC61850AgentBuilder : public IAgentBuilder {
  public:
  std::shared_ptr<IAgent> BuildAgent(BoardInfo& info) override;
  IBlobPusher* iblobpusher;
  std::function<int(IBlobPusher*)> blobDestroy;
};