#include "modbus_agent.h"

#include "util/util.h"

using namespace std;

ModbusAgent::ModbusAgent() : AbstractAgent("") {}

ModbusAgent::ModbusAgent(const std::string& params) : AbstractAgent(params) {
  params_.clear();
  SplitStringToMap(params, ';', '=', params_);
  params_str_ = params;
}

ModbusAgent::~ModbusAgent() {}
