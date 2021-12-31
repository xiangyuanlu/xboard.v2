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

    //未匹配到的話則通过worker_builder_ 创建worker

    //到对应的worker添加board

    return 0;
}

int WorkerManager::DelBoard(string resource_id) {}

int WorkerManager::UpdateBoard(string resource_id) {}

// list<shared_ptr<IWorker>> WorkerManager::GetWorker(string params)
// {
//     list<shared_ptr<IWorker>> workers;
//     // MATCH
//     // CREATE
//     return workers;
// }

void WorkerManager::StopAll() {}

void WorkerManager::SetWorkerBuilder(std::shared_ptr<IWorkerBuilder> builder)
{
    worker_builder_ = builder;
}