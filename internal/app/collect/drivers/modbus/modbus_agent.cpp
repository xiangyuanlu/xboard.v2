#include "modbus_agent.h"

using namespace std;

ModbusAgent::ModbusAgent()
{
}

ModbusAgent::ModbusAgent(string params)
{
    //根据参数创建transfer以及对于的采集线程(collect对象)
    auto worker = make_shared<CollectWorker>(params);
    workers_.push_back(worker);
}

ModbusAgent::~ModbusAgent()
{
}

int ModbusAgent::Match(string param)
{
    return 0;
}

CollectWorker::CollectWorker()
{
}

CollectWorker::CollectWorker(string param)
{
    // auto t = xbrother::transfer::CreateTransfer(param.c_str());
    // transfer_.reset(t);

    // thread tm(&CollectWorker::Collect, this);
    // collect_thread_.swap(tm);
}

CollectWorker::~CollectWorker()
{
}

int CollectWorker::Collect()
{
    return 0;
    // while (true)
    // {
    //     this_thread::sleep_for(1000ms);
    //     for (auto &board : boards_)
    //     {
    //         if (!board->board_info_->is_collect)
    //         {
    //             continue;
    //         }

    //         for (auto &cmd : board->read_commands_)
    //         {
    //             cmd->request_->pack();
    //             transfer_->Send(cmd->request_->buf, cmd->request_->buf.size());

    //             int recv_len = 0;

    //             for (int i = 0; i < 3; i++)
    //             {
    //                 if (cmd->response_->unpack() == 0)
    //                 {
    //                     break;
    //                 }

    //                 int len = transfer_->Recv(cmd->response_->buf + recv_len, cmd->response_->buf.size() - recv_len);

    //                 if (len > 0)
    //                 {
    //                     recv_len += len;
    //                 }
    //             }

    //             for (auto spot : cmd->spots_)
    //             {
    //                 spot->spot_parser_->Parse(&(cmd->response_->buf.at(0)), cmd->response_->buf.size(), spot->spot_value_.value);
    //             }
    //         }
    //     }
    // }
}