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

  int index;
  std::vector<std::thread> threads_to_join;  // 需要等待的线程列表
  
  {
    std::lock_guard<std::mutex> lock(mtx_thread_);
    if (num == concurrency_) return 0;
    index = concurrency_;
    
    if (num > index) {  //扩大线程数量
      concurrency_ = num;
      int readTrdNum =
          businessPool->size() / concurrency_;  //一个采集线程执行的命令数

      // 扩大线程时，只需要创建新线程，不需要 join
      for (; index < num; ++index) {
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
      // 移动需要 join 的线程对象到临时容器
      for (; num < index; ++num) {
        if (threads_[num].joinable()) {
          threads_to_join.push_back(std::move(threads_[num]));
        }
      }
    }
  }  // 释放锁
  
  // 使用异步方式等待线程结束，避免阻塞调用线程（如 HTTP 服务线程）
  if (!threads_to_join.empty()) {
    std::thread cleanup_thread([threads = std::move(threads_to_join)]() mutable {
      for (auto& thread : threads) {
        if (thread.joinable()) {
          thread.join();
        }
      }
    });
    cleanup_thread.detach();  // 分离清理线程，不阻塞当前线程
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
      if (cmdIdx + i >= (int)businessPool->size()) return 0;
      //向下转型，判断连接是否断开，调用读取函数
      auto business = businessPool->at(cmdIdx + i);
      auto basebuniss =
      std::dynamic_pointer_cast<IEC61850baseBusiness>(business);
      if (!basebuniss) return 0;
      auto temModel = basebuniss->model.lock();
      if (!temModel) return 0;
      auto temBoard = temModel->board.lock();
      if (!temBoard || temBoard->Deleted) return 0;
      basebuniss->collect();
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
}