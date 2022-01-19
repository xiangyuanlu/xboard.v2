#include "board.h"
#include "iotransfer/base/transfer.h"
#include <list>
#include <string>
#include <thread>

class CollectWorker
{
public:
    CollectWorker();
    CollectWorker(std::string param);
    ~CollectWorker();

    int Collect();

    std::shared_ptr<xbrother::transfer::ITransfer> transfer_;
    std::list<std::shared_ptr<Board>> boards_;

private:
    bool threadRun_;
    std::thread collect_thread_;
};