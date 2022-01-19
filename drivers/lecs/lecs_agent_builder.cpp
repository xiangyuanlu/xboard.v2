#include "lecs_agent_builder.h"

#include "lecs_agent.h"

using namespace std;

std::shared_ptr<IAgent> LecsAgentBuilder::BuildAgent(std::string params) { return make_shared<LecsAgent>(params); }