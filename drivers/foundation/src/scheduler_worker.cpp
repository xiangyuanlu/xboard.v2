#include "scheduler_worker.h"

#include <absl/cleanup/cleanup.h>

#include <iostream>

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
  if (num < 0 || num > threads_.size()) return -1;

  if (num == 0) {
    disposed_ = true;
  } else {
    disposed_ = false;
  }
  std::lock_guard<std::mutex> lock(mtx_thread_);
  if (num == concurrency_) return 0;
  int index = concurrency_;
  if (num > index) {  //扩大线程数量
    concurrency_ = num;

    int cmdTrdNum = agent_.commnds_.size() / concurrency_;

    for (; index < num; ++index) {
      if (threads_[index].joinable()) {
        threads_[index].join();
      }

      int cmdIdx = index * cmdTrdNum;
      int cmdNum = cmdTrdNum;
      if (index == num - 1) {
        cmdNum = agent_.commnds_.size() - cmdIdx;
      }
      std::string transParam = agent_.paramLine_;
      std::thread trd = std::thread([this, id = index, transParam, cmdIdx, cmdNum]() { this->Work(id, transParam, cmdIdx, cmdNum); });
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

int SchedulerWorker::Work(int id, const std::string& tranferParam, int cmdIdx, int cmdNum) {
  if (cmdNum < 1) return -1;  //分配的命令数量还不够1 直接退出
  //创建 Tranfer
  auto transPtr = xbrother::transfer::CreateTransfer(tranferParam.c_str());
  if (transPtr == nullptr) {
    return -1;
  }
  std::shared_ptr<xbrother::transfer::ITransfer> transfer(transPtr, [](xbrother::transfer::ITransfer* trans) { xbrother::transfer::Destory(trans); });
  if (transfer != nullptr) {
    transfer->Connect();
  }

  for (;;) {
    if (disposed_) return 0;  //整个SchedulerWorker要销毁

    if (id >= concurrency_) return 0;  //本线程不在并发线程数量范围内

    for (int i = 0; i < cmdNum;) {
      if (disposed_) return 0;
      auto cmd = agent_.commnds_[cmdIdx + i];
      std::shared_ptr<Board> board = cmd->board_.lock();
      if (board != nullptr) {
        if (board->Deleted) return 0;
        //监察是否存在写命令，优先处理写指令
        std::shared_ptr<ICommand> cmdWr;
        {
          std::lock_guard<std::mutex> lock(board->mtxWrCmd_);

          if (board->write_commands_.size() > 0) {
            cmdWr = board->write_commands_.front();
            board->write_commands_.pop_front();
          }
        }
        if (cmdWr != nullptr) {
          agent_.executor_->Exec(*cmdWr, *transfer);
          continue;
        }

        int rc = agent_.executor_->Exec(*cmd, *transfer);
        if ((rc == CommandStatus::kStatusOK) || (rc == CommandStatus::kStatusStop) || ((rc & 0xff00) == 0x0100)) {  //执行成功，或者超过重试次数
          i++;
        }
      } else {
        //设备被删除后退出
        return 0;
      }
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}