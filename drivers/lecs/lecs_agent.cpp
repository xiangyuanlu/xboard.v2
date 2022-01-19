#include "lecs_agent.h"

using namespace std;

LecsAgent::LecsAgent() {}

LecsAgent::LecsAgent(string params) {
  //根据参数创建transfer以及对于的采集线程(collect对象)
}

LecsAgent::~LecsAgent() {}

int LecsAgent::Match(string param) { return 0; }

int LecsAgent::Collect() {
  is_control = false;

  while (true) {
    for (auto &board : boards_) {
      for (auto &cmd : board->read_commands_) {
        std::unique_lock<std::mutex> lck(mtx);
        cmd->request_->pack();
        cmd->request_->buf;  // len
                             // transfer->send()

        while (true) {
          cmd->response_->buf;

          // transfer->recived(); 接收128长度的数据，收到多少返回多少

          cmd->response_->unpack();  // 返回值确认包是否接收完毕
          break;
        }

        for (auto spot : cmd->spots_) {
          spot->spot_parser_->Parse(&(cmd->response_->buf.at(0)), cmd->response_->buf.size(), spot->spot_value_.value);
        }
        if (is_control) insertion_.wait(lck);
      }
    }
  }
}
int LecsAgent::Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value) {}

CollectWorker::CollectWorker() {}

CollectWorker::CollectWorker(string param) {}

CollectWorker::~CollectWorker() {}