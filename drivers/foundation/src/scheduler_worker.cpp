#include "scheduler_worker.h"

#include <absl/cleanup/cleanup.h>

#include <iostream>

#include "abstract_agent.h"
#include "soemodbus/soe_app.h"
#include "soemodbus/soe_command.h"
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
  //同步添加TCP设备时每添加一个设备会连接一次，若tcp连接不存在，每次连接需等待超时，影响批量添加设备的实效性
  // if (transfer != nullptr) {
  //   transfer->Connect();
  // }

  for (;;) {
    if (disposed_) return 0;  //整个SchedulerWorker要销毁

    if (id >= concurrency_) return 0;  //本线程不在并发线程数量范围内

    for (int i = 0; i < cmdNum;) {
      if (disposed_) return 0;
      auto cmd = agent_.commnds_[cmdIdx + i];
      std::shared_ptr<Board> board = cmd->board_.lock();
      if (board != nullptr) {
        if (board->Deleted) return 0;
        //监察是否存在写命令，优先处理写指令,要从整个Agent去看
        std::shared_ptr<ICommand> cmdWr = agent_.GetControlCommand();
        if (cmdWr != nullptr) {
          agent_.executor_->Exec(*cmdWr, *transfer);
          continue;
        }

        int rc = agent_.executor_->Exec(*cmd, *transfer);
        if (CommandFinished(rc)) {
          i++;
        }

      } else {
        //设备被删除后退出
        return 0;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    if (0 == id && agent_.soe_commnds_.size() > 0) {
      auto& ins = SoeAppImpl::GetInstance();
      if (false == ins.IsInited()) {
        std::string lua_name = "";

        {
          auto cmd = agent_.soe_commnds_[0];
          std::shared_ptr<Board> board = cmd->board_.lock();
          if (board != nullptr && board->board_info_->reserved_fields.find("lua_file") != board->board_info_->reserved_fields.end()) {
            std::string lua_file = "/xbrother/app/xtemplate/protocol/" + lua_name;
            lua_name = board->board_info_->reserved_fields.at("lua_file");
          }
        }

        std::string lua_file = "/xbrother/app/xtemplate/protocol/" + lua_name;
        if (access(lua_file.c_str(), F_OK) != 0) {
          lua_file = "/opt/data/glusterfsdata/mount/xtemplate.v2/protocol/" + lua_name;
        }
        bool lua_f = ins.SetLuaFile(lua_file);
        if (false == lua_f) {
          continue;
        }
        ins.SetTransfer(*transfer);
      }

      for (auto& cmd : agent_.soe_commnds_) {
        if (nullptr != cmd) ins.ProcessSoe(cmd);
      }
    }
  }
}
