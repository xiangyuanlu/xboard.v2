#include "santak_agent.h"

#include "util/util.h"

SantakAgent::SantakAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<PingpongCommandExecutor>();
}

SantakAgent::~SantakAgent() {}