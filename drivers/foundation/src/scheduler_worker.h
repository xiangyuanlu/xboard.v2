#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "base/transfer.h"
#include "board.h"
class AbstractAgent;
class CollectThreadWatchdogCenter;
class SchedulerWorker {
  friend class AbstractAgent;
  friend class CollectThreadWatchdogCenter;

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
  bool IsSerialTransfer() const;
  void EnsureWatchdogRegistered();
  void WatchdogScan();
  void StartWorkerThread(int id, const std::string& transferParam,
                         int cmdIdx, int cmdNum);
  bool RestartThread(int id, const std::string& reason);
  void MarkThreadStarted(int id);
  void MarkThreadHeartbeat(int id);
  void MarkThreadExited(int id);
  bool MarkMissingThreadExited(int id, int nativeTid);
  bool IsNativeThreadAlive(int nativeTid) const;
  void BindTransfer(
      int id, const std::shared_ptr<xbrother::transfer::ITransfer>& transfer,
      const std::string& transferParam);
  void CloseStalledTransfer(int id);
  void ResetActiveTransfers(const std::string& state);
  void CloseAllTransfers(const std::string& reason);
  std::string CopyTransferParam(int id);
  int64_t NowMs() const;
  int LoadConfigInt(const std::string& key, int defaultValue) const;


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
  enum class WorkerRunState {
    Idle,
    Starting,
    Running,
    Stopping,
    Exited,
    Restarting
  };
  struct WorkerRuntime {
    std::atomic<WorkerRunState> state{WorkerRunState::Idle};
    std::atomic<uint> last_execnum{0};
    std::atomic<int64_t> last_active_ms{0};
    std::atomic<int64_t> last_restart_ms{0};
    std::atomic<int64_t> last_interrupt_ms{0};
    std::atomic<int> restart_count{0};
    std::atomic<int> native_tid{0};
    std::atomic<int> interrupt_attempts{0};
    std::atomic<bool> interrupt_requested{false};
    std::atomic<bool> interrupt_failure_reported{false};
    std::atomic<bool> normal_stop_requested{false};
    std::string transfer_param;  // protected by mtx_runtime_
    std::weak_ptr<xbrother::transfer::ITransfer> transfer;  // protected by mtx_runtime_
  };
  std::array<CollectThreadParm, 1000> collect_thread_parm_;
  std::array<WorkerRuntime, 1000> worker_runtime_;
  std::mutex mtx_runtime_;
  std::atomic<bool> watchdog_registered_{false};
  std::atomic<bool> watchdog_paused_{false};
  int watchdog_stall_ms_{30000};
  int watchdog_restart_cooldown_ms_{60000};
  int watchdog_max_interrupt_attempts_{3};
  std::atomic<bool> stopMonit_ = false;  //退出采集线程
};
