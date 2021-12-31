#include "modbus_worker_builder.h"
#include "modbus_worker.h"

using namespace std;

std::shared_ptr<IWorker> ModbusWorkerBuilder::BuildWorker(std::string params)
{
    return make_shared<ModbusWorker>(params);
}