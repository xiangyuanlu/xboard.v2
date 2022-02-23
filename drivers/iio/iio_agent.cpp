
#include "iio_agent.h"

#include "protocol/iio_command_executor.h"
#include "util/util.h"

IIOAgent::IIOAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<IIOCommandExecutor>();
}

IIOAgent::~IIOAgent() {}