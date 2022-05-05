#include "http_agent.h"

#include "http_command_executor.h"
#include "util/util.h"

HttpAgent::HttpAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<HttpCommandExecutor>();
}

HttpAgent::~HttpAgent() {}
