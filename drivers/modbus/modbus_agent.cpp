#include "modbus_agent.h"

#include "util/util.h"

using namespace std;

ModbusAgent::ModbusAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<PingpongCommandExecutor>();
}

ModbusAgent::~ModbusAgent() {}
