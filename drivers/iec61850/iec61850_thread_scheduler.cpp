#include "iec61850_thread_scheduler.h"

#include "iec61850_agent.h"

Threadscheduler::Threadscheduler(IEC61850Agent& agent) : agent_(agent) {}
Threadscheduler::~Threadscheduler() {
  disposed_ = true;

  for (auto& thread : threads_) {
    if (thread.joinable()) {
      thread.join();
    }
  }
}

int Threadscheduler ::Concurrency(int num, const std::string& flag) {
  if (num < 0 || num > int(threads_.size())) return -1;
  std::vector<std::shared_ptr<iec61850::IBusiness>>* businessPool;

  if (flag == "collect")
    businessPool = &agent_.collectPool;
  else
    businessPool = &agent_.blobPool;

  std::lock_guard<std::mutex> lock(mtx_thread_);
  if (num == concurrency_) return 0;
  int index = concurrency_;
  if (num > index) {  //扩大线程数量
    concurrency_ = num;
    int readTrdNum =
        businessPool->size() / concurrency_;  //一个采集线程执行的命令数

    for (; index < num; ++index) {
      if (threads_[index].joinable()) {
        threads_[index].join();
      }

      int cmdIdx = index * readTrdNum;  //新增线程读取开始处
      int cmdNum = readTrdNum;
      //如果只增加了一个线程，这个线程执行命令数为总数减去开始处
      if (index == num - 1) {
        cmdNum = businessPool->size() - cmdIdx;
      }

      std::thread trd = std::thread([this, id = index, cmdIdx, cmdNum, flag]() {
        this->Work(id, cmdIdx, cmdNum, flag);
      });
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

int Threadscheduler::Work(int id, int cmdIdx, int cmdNum, std::string flag) {
  // std::cout << "我是  " << id << " 号线程, 我执行从第 " << cmdIdx
  //           << " 个开始的 " << cmdNum << " 个业务"
  //           << "业务类型" << flag << std::endl;
  if (cmdNum < 1) return -1;  //分配的命令数量还不够1 直接退出
  std::vector<std::shared_ptr<iec61850::IBusiness>>* businessPool;
  if (flag == "collect")
    businessPool = &agent_.collectPool;
  else
    businessPool = &agent_.blobPool;
  for (;;) {
    if (disposed_) return 0;  //整个Scheduler要销毁

    if (id >= concurrency_) return 0;  //本线程不在并发线程数量范围内

    for (int i = 0; i < cmdNum; i++) {
      if (disposed_) return 0;
      //向下转型，判断连接是否断开，调用读取函数
      auto business = businessPool->at(cmdIdx + i);
      auto basebuniss =
          std::dynamic_pointer_cast<IEC61850baseBusiness>(business);
      auto temBoard = basebuniss->model.lock()->board.lock();

      if (temBoard != nullptr) {
        if (temBoard->Deleted) return 0;
        //采集
        basebuniss->collect();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

      } else {
        //设备被删除后退出
        return 0;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
}