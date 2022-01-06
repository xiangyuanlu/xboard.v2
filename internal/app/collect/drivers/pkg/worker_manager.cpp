#include "worker_manager.h"
using namespace std;

WorkerManager::WorkerManager()
{
}

WorkerManager::~WorkerManager()
{
}

int WorkerManager::AddBoard(std::shared_ptr<Board> board)
{
    // 判断是新建worker还是添加到已有worker中(遍歷worker 的 match 方法)
    string transfer_param = board->board_info_->transfer_param;

    for (auto &worker : workers_)
    {
        if (worker->Match(transfer_param))
        {
            worker->AddBoard(board);
            return 0;
        }
    }

    //未匹配到的話則通过worker_builder_ 创建worker
    auto worker = worker_builder_->BuildWorker(transfer_param);

    //到对应的worker添加board
    worker->AddBoard(board);
    worker->Start();
    workers_.push_back(worker);
    //
    return 0;
}

int WorkerManager::DelBoard(string resource_id)
{
    for (auto &worker : workers_)
    {
        worker->DelBoard(resource_id);
    }
    return 0;
}

int WorkerManager::UpdateBoard(shared_ptr<Board> board)
{
    for (auto &worker : workers_)
    {
        worker->UpdateBoard(board);
    }
    return 0;
}

void WorkerManager::StopAll()
{
    for (auto &worker : workers_)
    {
        worker->Stop();
    }
}

void WorkerManager::SetWorkerBuilder(std::shared_ptr<IWorkerBuilder> builder)
{
    worker_builder_ = builder;
}