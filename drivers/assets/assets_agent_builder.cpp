#include "assets_agent_builder.h"

#include "assets_agent.h"

using namespace std;

std::shared_ptr<IAgent> ModbusAgentBuilder::BuildAgent(std::string params) { return make_shared<ModbusAgent>(params); }