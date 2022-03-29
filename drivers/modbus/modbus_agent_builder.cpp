#include "modbus_agent_builder.h"

#include "modbus_agent.h"

using namespace std;

std::shared_ptr<IAgent> ModbusAgentBuilder::BuildAgent(BoardInfo& info) {
  return make_shared<ModbusAgent>(info.transfer_param);
}