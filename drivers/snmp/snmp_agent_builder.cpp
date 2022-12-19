#include "snmp_agent_builder.h"

#include "snmp_agent.h"

std::shared_ptr<IAgent> SnmpAgentBuilder::BuildAgent(BoardInfo& info) {
  return std::make_shared<SnmpAgent>(info.transfer_param);
}