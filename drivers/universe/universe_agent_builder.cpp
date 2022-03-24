#include "universe_agent_builder.h"

#include "universe_agent.h"

using namespace std;

std::shared_ptr<IAgent> UniverseAgentBuilder::BuildAgent(std::string params) {
  return make_shared<UniverseAgent>(params);
}