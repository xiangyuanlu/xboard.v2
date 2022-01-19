#include "scheduler_worker.h"

using namespace std;

CollectWorker::CollectWorker()
{
}

CollectWorker::CollectWorker(string param)
{
    threadRun_ = true;
    auto t = xbrother::transfer::CreateTransfer(param.c_str());
    transfer_.reset(t);

    thread tm(&CollectWorker::Collect, this);
    collect_thread_.swap(tm);
}

CollectWorker::~CollectWorker()
{
    threadRun_ = false;
}

int CollectWorker::Collect()
{
    return 0;
    while (threadRun_)
    {

        if (boards_.empty())
        {
            this_thread::sleep_for(100ms);
            continue;
        }

        for (auto &board : boards_)
        {
            if (!board->board_info_->is_collect)
            {
                continue;
            }

            for (auto &cmd : board->read_commands_)
            {
                cmd->request_->pack();
                transfer_->Send((const char *)&(cmd->request_->buf[0]), cmd->request_->buf.size());

                int recv_len = 0;

                for (int i = 0; i < 3; i++)
                {
                    if (cmd->response_->unpack() == 0)
                    {
                        break;
                    }

                    int len = transfer_->Recv((char *)&(cmd->response_->buf[recv_len]), cmd->response_->buf.size() - recv_len);

                    if (len > 0)
                    {
                        recv_len += len;
                    }
                    // chaoshi
                }

                for (auto spot : cmd->spots_)
                {
                    spot->spot_parser_->Parse(&(cmd->response_->buf.at(0)), cmd->response_->buf.size(), spot->spot_value_.value);
                }
            }
        }
    }
}