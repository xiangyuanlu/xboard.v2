#include "scheduler_worker.h"

using namespace std;

SchedulerWorker::SchedulerWorker() {}

SchedulerWorker::SchedulerWorker(string param) {
  threadRun_ = true;
  auto t = xbrother::transfer::CreateTransfer(param.c_str());
  transfer_.reset(t);

  thread tm(&SchedulerWorker::Collect, this);
  collect_thread_.swap(tm);
}

SchedulerWorker::~SchedulerWorker() { threadRun_ = false; }

int SchedulerWorker::AddBoard(std::shared_ptr<Board> board) {
  boards_.push_back(board);
  return 0;
}

int SchedulerWorker::DelBoard(std::string resource_id) {
  auto iter = boards_.begin();
  for (iter; iter != boards_.end(); iter++) {
    if ((*iter)->board_info_->resource_id == resource_id) {
      boards_.erase(iter);
      break;
    }
  }
  return 0;
}

int SchedulerWorker::Collect() {
  return 0;
  while (threadRun_) {
    if (boards_.empty()) {
      this_thread::sleep_for(100ms);
      continue;
    }

    char buffer[512];

    for (auto &board : boards_) {
      if (!board->board_info_->is_collect) {
        continue;
      }

      for (auto &cmd : board->read_commands_) {
        // this_thread::sleep_for(board->board_info_->limit_interval);
        this_thread::sleep_for(100ms);
        cmd->request_->pack();
        transfer_->Send((const char *)cmd->request_->buf.data(),
                        cmd->request_->buf.size());

        int recv_len = 0;
        cmd->response_->buf.clear();
        for (;;) {
          // TODO 此处应填写设备超时时间
          int sz = transfer_->Recv(buffer, 512, recv_len == 0 ? 3000 : 20);

          if (sz <= 0) break;

          for (int i = 0; i < sz; i++) {
            cmd->response_->buf.push_back(buffer[i]);
          }
          int rc = cmd->response_->unpack();
          if (rc == 0) {
            break;
          }
        }

        for (auto spot : cmd->spots_) {
          spot->spot_parser_->Parse(&(cmd->response_->buf.at(0)),
                                    cmd->response_->buf.size(),
                                    spot->spot_value_.value);
        }
      }
    }
  }
}