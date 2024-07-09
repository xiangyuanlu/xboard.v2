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

 private:
  std::atomic<bool> disposed_ = false;  //本对象是否要销毁
  std::mutex mtx_thread_;
  std::atomic<int> concurrency_ = 0;       //并发数量
  std::array<std::thread, 1000> threads_;  //一个Agent下最大支持64个线程
  AbstractAgent& agent_;
  std::thread monitor_;
  std::atomic<uint> execnum_;
  std::atomic<bool> stopMonit_ = false;  //退出采集线程
};
