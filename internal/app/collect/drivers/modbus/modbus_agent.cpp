#include "modbus_agent.h"

using namespace std;

ModbusAgent::ModbusAgent()
{
}

ModbusAgent::ModbusAgent(string params)
{
    //根据参数创建transfer以及对于的采集线程(collect对象)
    auto worker = make_shared<CollectWorker>(params);
    workers_.push_back(worker);
}

ModbusAgent::~ModbusAgent()
{
}

int ModbusAgent::Match(string param)
{
    return 0;
}
