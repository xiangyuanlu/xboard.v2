#pragma once
// #include "../../../../../../../pkg/iotransfer/transfer.h"
#include "agent.h"
using namespace std;

class CollectWorker
{
public:
    CollectWorker();
    CollectWorker(std::string param);
    ~CollectWorker();

    int Collect();

    // std::shared_ptr<xbrother::transfer::ITransfer> transfer_;
    std::list<std::shared_ptr<Board>> boards_;

private:
    std::thread collect_thread_;
};

class ModbusAgent : public IAgent
{
public:
    ModbusAgent();
    ModbusAgent(std::string params);

    ~ModbusAgent();

    int Match(string params) override;

    std::list<shared_ptr<CollectWorker>> workers_;
};