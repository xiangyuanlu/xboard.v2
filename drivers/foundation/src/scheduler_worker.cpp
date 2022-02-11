#include "scheduler_worker.h"

#include <absl/cleanup/cleanup.h>

#include "abstract_agent.h"
using namespace std;

SchedulerWorker::SchedulerWorker(AbstractAgent& agent) : agent_(agent) {}

SchedulerWorker::~SchedulerWorker() {
  disposed_ = true;

  for (auto& thread : threads_) {
    if (thread.joinable()) {
      thread.join();
    }
  }
}

int SchedulerWorker::Concurrency(int num) {
  if (num < 0 || num >= threads_.size()) return -1;

  std::lock_guard<std::mutex> lock(mtx_thread_);
  if (num == concurrency_) return 0;
  int index = concurrency_;
  if (num > index) {  //扩大线程数量
    concurrency_ = num;
    for (; index < num; ++index) {
      if (threads_[index].joinable()) {
        threads_[index].join();
      }
      std::thread trd([this, id = index] { this->Work(id); });
      threads_[index] = std::move(trd);
    }
  } else {  //缩小线程数量
    concurrency_ = num;
    for (; num < index; ++num) {
      if (threads_[num].joinable()) {
        threads_[num].join();
      }
    }
  }
  return 0;
}

int SchedulerWorker::Work(int id) {
  for (;;) {
    if (disposed_) return 0;  //整个SchedulerWorker要销毁

    if (id >= concurrency_) return 0;  //本线程不在并发线程数量范围内

    auto schedCtx = agent_.GetSchedContext();  //
    if (schedCtx == nullptr) {
      std::this_thread::sleep_for(50ms);
      continue;
    }
    auto board = schedCtx->GetBoard();
    if (board == nullptr) {  // Board被删除了
      std::this_thread::sleep_for(50ms);
      continue;
    }

    auto transfer = schedCtx->GetTransfer();
    if (transfer == nullptr) {
      std::this_thread::sleep_for(50ms);
      continue;
    }

    for (auto& cmd : board->read_commands_) {
      if (board->Deleted) break;
      agent_.executor_->Exec(*cmd, *transfer);
    }
  }
}