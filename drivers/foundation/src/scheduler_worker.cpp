#include "scheduler_worker.h"

#include <absl/cleanup/cleanup.h>

#include "abstract_agent.h"
using namespace std;

SchedulerWorker::SchedulerWorker() {}

SchedulerWorker::SchedulerWorker(string param) {
  threadRun_ = true;
  auto t = xbrother::transfer::CreateTransfer(param.c_str());
  transfer_.reset(t);

  thread tm(&SchedulerWorker::Collect, this);
  collect_thread_.swap(tm);
}

SchedulerWorker::~SchedulerWorker() {
  threadRun_ = false;
  collect_thread_.join();  //必须等待线程结束
}

int SchedulerWorker::Collect() {
  while (threadRun_) {
    std::shared_ptr<AbstractAgent> agent = agent_.lock();

    if (agent == nullptr) {
      this_thread::sleep_for(10ms);
      continue;
    }
    std::shared_ptr<Board> board = agent->PopBoard();

    if (board == nullptr) {
      this_thread::sleep_for(10ms);
      continue;
    }

    absl::Cleanup clean = [&]() { agent->PushBoard(board); };

    char buffer[512];

    if (!board->board_info_->is_collect) {
      continue;
    }

    for (auto &cmd : board->read_commands_) {
      if (board->Deleted) {
        break;
      }
      // ProcessControl(); // 优先处理写命令
      this_thread::sleep_for(std::chrono::milliseconds(board->board_info_->limit_interval));
      if (threadRun_ == false) {
        break;
      }
      cmd->request_->pack();
      transfer_->Flush();
      transfer_->Send((const char *)cmd->request_->buf.data(), cmd->request_->buf.size());

      int recv_len = 0;
      cmd->response_->buf.clear();
      for (;;) {
        // TODO 此处应填写设备超时时间
        int sz = transfer_->Recv(buffer, 512, recv_len == 0 ? -1 : 20);
        if (threadRun_ == false) {
          break;
        }
        if (sz <= 0) break;

        for (int i = 0; i < sz; i++) {
          cmd->response_->buf.push_back(buffer[i]);
        }
        int rc = cmd->response_->unpack();
        if (rc == 0) {
          break;
        }
      }
      if (threadRun_ == false) {
        break;
      }
      for (auto spot : cmd->spots_) {
        if (threadRun_ == false) {
          break;
        }
        spot->spot_parser_->Parse(cmd->response_->buf.data(), cmd->response_->buf.size(), spot->spot_value_.value);
      }
    }
  }

  return 0;
}