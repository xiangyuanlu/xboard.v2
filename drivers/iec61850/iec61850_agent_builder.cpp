#include "iec61850_agent_builder.h"

#include "iec61850_agent.h"

std::shared_ptr<IAgent> IEC61850AgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<IEC61850Agent>(info.transfer_param, iblobpusher, blobDestroy);
}