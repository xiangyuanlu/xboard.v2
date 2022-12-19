#include "universe_agent_builder.h"

#include "universe_agent.h"

using namespace std;

std::shared_ptr<IAgent> UniverseAgentBuilder::BuildAgent(BoardInfo& info) { return make_shared<UniverseAgent>(info); }