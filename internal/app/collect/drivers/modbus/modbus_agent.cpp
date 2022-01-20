#include "modbus_agent.h"

#include "string_util.h"

using namespace std;

ModbusAgent::ModbusAgent() {}

ModbusAgent::ModbusAgent(string params) {
  params_.clear();
  SplitStringToMap(params, ';', '=', params_);
  params_str_ = params;
}

ModbusAgent::~ModbusAgent() {}

int ModbusAgent::Start() {
  //根据参数创建transfer以及对于的采集线程(collect对象)
  auto worker = make_shared<SchedulerWorker>(params_str_);
  workers_.push_back(worker);
  return 0;
}