#include "http_agent_builder.h"

#include "http_agent.h"

using namespace std;

std::shared_ptr<IAgent> HttpAgentBuilder::BuildAgent(BoardInfo& info) {
  return make_shared<HttpAgent>(info.transfer_param);
}