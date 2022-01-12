#pragma once
#include "../../../../../../../pkg/iotransfer/transfer.h"
#include "../pkg/agent.h"
using namespace std;

class CollectWorker
{
public:
    CollectWorker();
    CollectWorker(std::string param);
    ~CollectWorker();

    ITransfer *transfer_;
};

class ModbusAgent : public IAgent
{
public:
    ModbusAgent();
    ModbusAgent(std::string params);

    ~ModbusAgent();

    int Match(string params) override;

    int Collect();

    std::list<std::shared_ptr<Board>> boards_;
};