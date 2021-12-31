#pragma once
#include "../pkg/worker.h"

using namespace std;

class ModbusWorker : public IWorker
{
public:
    ModbusWorker();
    ModbusWorker(std::string params);

    ~ModbusWorker();

    int match(string params) override;

    int Collect();
};