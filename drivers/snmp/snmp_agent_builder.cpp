#include "snmp_agent.h"
#include "snmp_agent_builder.h"

std::shared_ptr<IAgent> SnmpAgentBuilder::BuildAgent(std::string params) { return std::make_shared<SnmpAgent>(params); }