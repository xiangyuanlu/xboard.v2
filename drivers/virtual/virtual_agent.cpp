#include "virtual_agent.h"

#include "util/util.h"
#include "virtual_command_executor.h"

VirtualAgent::VirtualAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<VirtualCommandExecutor>();
}

VirtualAgent::~VirtualAgent() {}