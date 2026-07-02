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

  /**
   * @brief 采集工作线程
   *
   * @param id 线程编号 从0开始
   * @param tranferParam 此线程ITransfer参数
   * @param cmdIdx 命令起始索引
   * @param cmdNum 命令总个数
   * @return int 0 成功
   */
  int Work(int id, const std::string& tranferParam, int cmdIdx, int cmdNum);
  int ProcessPriority(int cmdIdx, int cmdNum, std::vector<std::shared_ptr<ICommand>>& commnds);
  void bind_thread_to_cpu(pthread_t thread, int cpu_id);

 private:
  std::atomic<bool> disposed_ = false;  //本对象是否要销毁
  std::mutex mtx_thread_;
  static constexpr int kMaxCollectThreads = 1000;
  std::atomic<int> concurrency_ = 0;                         //并发数量
  std::array<std::thread, kMaxCollectThreads> threads_;       //一个Agent下最大支持线程数
  AbstractAgent& agent_;
  std::atomic<int> cpu_index_ = 0;
  std::atomic<int> num_cpus_av_ = 0;
  struct CollectThreadParm {
    std::atomic<uint> execnum_;
    std::atomic<int> cmdindex_;
    std::atomic<int> cmdnum_;
    CollectThreadParm() {
      execnum_ = 0;
      cmdindex_ = 0;
      cmdnum_ = 0;
    }
    CollectThreadParm(uint execnum, int cmdindex, int cmdnum) {
      execnum_ = execnum;
      cmdindex_ = cmdindex;
      cmdnum_ = cmdnum;
    }
    CollectThreadParm& operator=(const CollectThreadParm& rhs) {
      if (this != &rhs) {
        this->cmdindex_.store(rhs.cmdindex_.load());
        this->cmdnum_.store(rhs.cmdnum_.load());
        this->execnum_.store(rhs.execnum_.load());
      }
      return *this;
    }
    CollectThreadParm(const CollectThreadParm& rhs) {
      if (this != &rhs) {
        this->cmdindex_.store(rhs.cmdindex_.load());
        this->cmdnum_.store(rhs.cmdnum_.load());
        this->execnum_.store(rhs.execnum_.load());
      }
    }
  };
  std::array<CollectThreadParm, kMaxCollectThreads> collect_thread_parm_;
  std::atomic<bool> stopMonit_ = false;  //退出采集线程
  std::shared_ptr<xbrother::transfer::ITransfer> transfer_ = nullptr;
};
