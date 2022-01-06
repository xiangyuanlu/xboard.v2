#pragma once
#include "../pkg/worker.h"

using namespace std;

class ModbusWorker : public IWorker
{
public:
    ModbusWorker();
    ModbusWorker(std::string params);

    ~ModbusWorker();

    int Match(string params) override;

    int Collect();

    std::list<std::shared_ptr<Board>> boards_;
};