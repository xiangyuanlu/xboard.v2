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
    // 判断是新建worker还是添加到已有worker中
    string transfer_param = board->board_info_->transfer_param;

    //找到对应的worker然后添加board
    return 0;
}

int WorkerManager::DelBoard(string resource_id) {}

int WorkerManager::UpdateBoard(string resource_id) {}

int WorkerManager::GetWorker(string params) {}

int WorkerManager::CreatWorker(string params) {}

void WorkerManager::StopAll() {}
