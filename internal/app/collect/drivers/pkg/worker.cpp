#include "worker.h"

using namespace std;

int IWorker::Start()
{
    //
    return 0;
}

int IWorker::Stop()
{
    return 0;
}

int IWorker::AddBoard(shared_ptr<Board> board)
{
    return 0;
}

int IWorker::DelBoard(string resource_id)
{
    return 0;
}

int IWorker::UpdateBoard(shared_ptr<Board> board)
{
    return 0;
}

int IWorker::Match(string params)
{
    return 0;
}
