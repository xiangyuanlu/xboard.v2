#include <array>
#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "base/transfer.h"
#include "board.h"
class AbstractAgent;
class SchedulerWorker {
  friend class AbstractAgent;

 public:
  SchedulerWorker(AbstractAgent& agent);

  ~SchedulerWorker();

 private:
  int Concurrency(int num);  //设置并发的线程数量

  int Work(int id);  // id为线程索引

 private:
  std::atomic<bool> disposed_ = false;  //本对象是否要销毁
  std::mutex mtx_thread_;
  std::atomic<int> concurrency_ = 0;     //并发数量
  std::array<std::thread, 64> threads_;  //一个Agent下最大支持64个线程
  AbstractAgent& agent_;
};