#include "assets_agent_builder.h"

#include "assets_agent.h"

using namespace std;

std::shared_ptr<IAgent> ModbusAgentBuilder::BuildAgent(BoardInfo& info) {
  return make_shared<ModbusAgent>(info.transfer_param);
}