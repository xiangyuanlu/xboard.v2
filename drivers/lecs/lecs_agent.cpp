
#include "lecs_agent.h"

#include "util/util.h"

LecsAgent::LecsAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<PingpongCommandExecutor>();
}

LecsAgent::~LecsAgent() {}