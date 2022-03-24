#include "universe_agent.h"

#include "universe_command_executor.h"
#include "util/util.h"

UniverseAgent::UniverseAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<UniverseCommandExecutor>();
}

UniverseAgent::~UniverseAgent() {}
