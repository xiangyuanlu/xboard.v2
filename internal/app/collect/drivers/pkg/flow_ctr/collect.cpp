#include "collect.h"
#include "../board.h"
using namespace std;

int Collect::Run()
{
    Board board;

    for (auto &cmd : board.read_commands_)
    {
        cmd->request_->pack();
        cmd->request_->buf;
        int len = cmd->request_->buf.size();
        // transfer->send()

        while (true)
        {
            cmd->response_->buf;

            // transfer->recived(); 接收128长度的数据，收到多少返回多少

            cmd->response_->unpack(); // 返回值确认包是否接收完毕
            break;
        }

        for (auto spot : cmd->spots_)
        {
            spot->spot_parser_->Parse(cmd->response_->buf, cmd->response_->buf.siez());
        }
        }
}