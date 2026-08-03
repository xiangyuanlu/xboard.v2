#include "scheduler_worker.h"

#include <errno.h>
#include <sched.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <unordered_map>
#include <utility>
#include <vector>

#include <sched.h>
#include <stdio.h>

#include "abstract_agent.h"
#include "collect_thread_watchdog.h"
#include "config/collect_config.h"
#include "internal/pkg/env/env.h"
#include "log/log.h"
#include "pkg/util/strings/x_split.h"
#include "soemodbus/soe_app.h"
#include "soemodbus/soe_command.h"
using namespace std;

namespace {
// std::this_thread::sleep_for in this toolchain's libstdc++ ends up calling
// clock_nanosleep(CLOCK_REALTIME, 0=relative, ...), which means any wall-clock
// jump (e.g. cron-driven `ntpdate -b`) can stretch a "1s" sleep into minutes
// or days and freeze the calling collect thread. Use CLOCK_MONOTONIC instead.
inline void monotonic_sleep_ms(int ms) {
  if (ms <= 0) return;
  struct timespec ts;
  ts.tv_sec  = ms / 1000;
  ts.tv_nsec = (ms % 1000) * 1000000L;
  while (clock_nanosleep(CLOCK_MONOTONIC, 0, &ts, &ts) == EINTR) {}
}

inline int current_native_tid() {
  return static_cast<int>(syscall(SYS_gettid));
}
}  // namespace

SchedulerWorker::SchedulerWorker(AbstractAgent& agent) : agent_(agent) {
  cpu_index_.store(0);
  try
  {
    if (sysconf(_SC_NPROCESSORS_ONLN) < 1) {
      Error("number of CPUs is less than 1");
      num_cpus_av_.store(1);
    } else {
      num_cpus_av_.store(sysconf(_SC_NPROCESSORS_ONLN));
    }
  }
  catch(const std::exception& e)
  {
    Error("fail to get number of CPUs:{}", e.what());
    num_cpus_av_.store(1);
  }
  catch(...)
  {
    Error("fail to get number of CPUs");
    num_cpus_av_.store(1);
  }
  num_cpus_av_.store(num_cpus_av_ > 2 ? 2 : 1);
  watchdog_stall_ms_ = LoadConfigInt("collect_thread_watchdog_stall_ms", 30000);
  watchdog_restart_cooldown_ms_ = LoadConfigInt(
      "collect_thread_watchdog_restart_cooldown_ms", 60000);
  watchdog_max_interrupt_attempts_ = LoadConfigInt(
      "collect_thread_watchdog_max_interrupt_attempts", 3);
}

SchedulerWorker::~SchedulerWorker() {
  disposed_ = true;
  stopMonit_.store(true);
  watchdog_paused_ = true;
  CloseAllTransfers("worker destructor");

  if (watchdog_registered_.exchange(false)) {
    CollectThreadWatchdogCenter::Instance().Unregister(this);
  }

  if (monit_thread_.joinable()) {
    monit_thread_.join();
  }

  // 两阶段停止：锁内 move 待回收线程，锁外 join，避免永久不返回的
  // 工作线程卡住 mtx_thread_ 导致其它 Concurrency/Reset 全部阻塞。
  std::vector<std::pair<int, std::thread>> joining;
  {
    std::lock_guard<std::mutex> lock(mtx_thread_);
    concurrency_.store(0);
    for (size_t i = 0; i < threads_.size(); ++i) {
      worker_runtime_[i].normal_stop_requested.store(true);
      worker_runtime_[i].state.store(WorkerRunState::Stopping);
      if (threads_[i].joinable()) {
        joining.emplace_back(static_cast<int>(i), std::move(threads_[i]));
      } else {
        CleanupJoinedWorker(static_cast<int>(i));
      }
    }
  }
  for (auto& item : joining) {
    const int id = item.first;
    JoinWorkerThread(id, item.second, CopyTransferParam(id));
    CleanupJoinedWorker(id);
  }
}

int SchedulerWorker::Concurrency(int num) {
  if (num < 0 || num > static_cast<int>(threads_.size())) return -1;

  std::unique_lock<std::mutex> lock(mtx_thread_);
  if (num == concurrency_.load()) return 0;

  struct WatchdogPauseGuard {
    explicit WatchdogPauseGuard(std::atomic<bool>& paused) : paused_(paused) {
      paused_.store(true);
    }
    ~WatchdogPauseGuard() { paused_.store(false); }
    std::atomic<bool>& paused_;
  } pause_guard(watchdog_paused_);

  int index = concurrency_.load();
  if (num == 0) {
    Info("Concurrency(0)");
    ResetActiveTransfers("cancel");
  } else {
    Info("Concurrency:{}", num);
    ResetActiveTransfers("active");
  }

  if (num > index) {  //扩大线程数量
    int processes = num;
    if (agent_.commnds_.empty()) {
      concurrency_.store(0);
      Info("start 0 threads, command list is empty");
      return 0;
    }

    if (agent_.commnds_.size() < static_cast<size_t>(num)) {
      processes = static_cast<int>(agent_.commnds_.size());
    }
    concurrency_.store(processes);

    int cmdTrdNum = static_cast<int>(agent_.commnds_.size()) / concurrency_.load();
    for (; index < processes; ++index) {
      if (threads_[index].joinable()) {
        // 扩容路径针对已退出线程回收槽位，仍持锁 join；先检查 done_ 异常告警
        JoinWorkerThread(index, threads_[index], CopyTransferParam(index));
        CleanupJoinedWorker(index);
      }

      int cmdIdx = index * cmdTrdNum;
      int cmdNum = cmdTrdNum;
      if (index == processes - 1) {
        cmdNum = static_cast<int>(agent_.commnds_.size()) - cmdIdx;
      }
      StartWorkerThread(index, agent_.paramLine_, cmdIdx, cmdNum);
    }
    EnsureWatchdogRegistered();
    EnsureHeartbeatMonitorStarted();
    Info("start {} threads", processes);
  } else {  //缩小线程数量：锁内标记并 move，锁外 join
    Info("start join collect thread....");
    concurrency_.store(num);
    std::vector<std::pair<int, std::thread>> joining;
    joining.reserve(static_cast<size_t>(index - num));
    for (int id = num; id < index; ++id) {
      worker_runtime_[id].normal_stop_requested.store(true);
      worker_runtime_[id].state.store(WorkerRunState::Stopping);
      CloseStalledTransfer(id);
      if (threads_[id].joinable()) {
        joining.emplace_back(id, std::move(threads_[id]));
      } else {
        CleanupJoinedWorker(id);
      }
    }
    lock.unlock();
    for (auto& item : joining) {
      const int id = item.first;
      JoinWorkerThread(id, item.second, CopyTransferParam(id));
      CleanupJoinedWorker(id);
    }
    Info("join collect thread success, index {}, num {}", index, num);
  }
  return 0;
}

int SchedulerWorker::Work(int id, const std::string& tranferParam, int cmdIdx, int cmdNum) {
  if (cmdIdx < 0 || cmdNum < 1) {
    Error("order number is less than threads");
    return -1;
  }  //分配的命令数量还不够1 直接退出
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
  BindTransfer(id, transfer, tranferParam);
  pthread_setname_np(pthread_self(), "collect");

  std::vector<std::shared_ptr<ICommand>> commnds;
  //处理优先级配置
  Debug("transParams of this scheduler:{}", tranferParam);
  ProcessPriority(cmdIdx, cmdNum, commnds);
  int collect_index = 0;  //首轮所有优先级的命令都要采集一次
  Info("{} thread has been started!, order begin {}, num {}", tranferParam,
       cmdIdx, cmdNum);
  collect_thread_parm_[id].execnum_ = 0;
  MarkThreadHeartbeat(id);
  for (;;) {
    MarkThreadHeartbeat(id);
    if(0 == concurrency_.load()){
        Error("thread {} id:{} exit, because concurrency_ = zero", tranferParam, id);
        return 0;
    }
    //整个SchedulerWorker要销毁
    if (disposed_.load()) {
      Error("thread {} exit, because SchedulerWorker will be destroyed",
            tranferParam);
      return 0;
    }
    //本线程不在并发线程数量范围内
    if ((id >= concurrency_.load()) || (concurrency_.load() == 0)) {
      Error("thread {} exit, because id|{} > concurrency_|{}", tranferParam, id,
            concurrency_.load());
      return 0;
    }
    if (agent_.commnds_.empty() && agent_.soe_commnds_.empty()) {
      monotonic_sleep_ms(1000);
    }
    int deletedNum = 0;

    for (int i = 0; i < commnds.size();) {
      if(0 == concurrency_.load()){
          Error("thread {} id:{} exit, because concurrency_ = zero", tranferParam, id);
          return 0;      
      }

      if (disposed_.load()) {
        Error("thread {} exit, because SchedulerWorker will be destroyed",
              tranferParam);
        return 0;
      }

      if ((id >= concurrency_.load()) || (concurrency_.load() == 0)) {
        Error("thread {} exit, because id|{} > concurrency_|{}", tranferParam,
              id, concurrency_.load());
        return 0;
      }

      // 用于标记程序还在运行
      ++collect_thread_parm_[id].execnum_;
      MarkThreadHeartbeat(id);

      auto cmd = commnds[i];
      {
        //优先级采集
        auto cmd_ptr = std::dynamic_pointer_cast<Command>(cmd);
        if (collect_index % cmd_ptr->priority_ != cmd_ptr->group_in_priority_) {
          i++;
          continue;
        }
      }

      std::shared_ptr<Board> board = cmd->board_.lock();
      if (board != nullptr) {
        if (board->Deleted) {
          ++deletedNum;
          ++i;
          continue;
        }
        //监察是否存在写命令，优先处理写指令,要从整个Agent去看
        std::shared_ptr<ICommand> cmdWr = agent_.GetControlCommand();
        try {
          if (cmdWr != nullptr) {
            agent_.executor_->Exec(*cmdWr, *transfer);
            continue;
          }
          int rc = agent_.executor_->Exec(*cmd, *transfer);
          if (CommandFinished(rc)) {
            i++;
          }
        } catch (const std::exception& e) {
          Error("exec cath exception {}", e.what());
          // 执行出异常了，也要跳过该指令，以免阻塞
          ++i;
        } catch (...) {
          Error("exec cath exception!!!");
          // 执行出异常了，也要跳过该指令，以免阻塞
          ++i;
        }

      } else {
        //设备被删除后退出
        ++deletedNum;
        ++i;
        continue;
      }
    }

    // 兼容只有控制测点没有读测点的场景
    if ((commnds.size() > 0) && (deletedNum == commnds.size())) {
      Error("thread {} exit, all board are deleted", tranferParam);
      return 0;
    }

    // 用于标记程序还在运行
    ++collect_thread_parm_[id].execnum_;
    MarkThreadHeartbeat(id);

    //监察是否存在写命令，优先处理写指令,要从整个Agent去看
    std::shared_ptr<ICommand> cmdWr = agent_.GetControlCommand();
    if (cmdWr != nullptr) {
      agent_.executor_->Exec(*cmdWr, *transfer);
    }

    ++collect_index;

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
          std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
          lua_file = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/protocol/" + lua_name;
        }
        bool lua_f = ins.SetLuaFile(lua_file);
        if (false == lua_f) {
          continue;
        }
        ins.SetTransfer(*transfer);
      }

      for (auto& cmd : agent_.soe_commnds_) {
        // 用于标记程序还在运行
        ++collect_thread_parm_[id].execnum_;
        MarkThreadHeartbeat(id);
        try {
          if (nullptr != cmd) ins.ProcessSoe(cmd);
        } catch (const std::exception& e) {
          Error("exec cath exception {}", e.what());
        } catch (...) {
          Error("exec cath exception!!!");
        }
      }
    }
  }
}

int SchedulerWorker::ProcessPriority(int cmdIdx, int cmdNum, std::vector<std::shared_ptr<ICommand>>& commnds) {
  //-------------------------------优先级--------------------------------//
  //设置配置中的默认优先级，点表中的优先级高于配置中的优先级
  {
    std::string priorityInConfig;
    int priority = 1;

    for (int i = 0; i < cmdNum; i++) {
      auto cmd = std::dynamic_pointer_cast<Command>(agent_.commnds_[cmdIdx + i]);
      if (!cmd->spots_.empty()) {
        switch (cmd->spots_[0]->spot_type) {
          case XbrotherSpotType::SAnalog:
            CollectConfig::Instance().ConfigGet("analog", priorityInConfig);
            break;
          case XbrotherSpotType::SDigit:
            CollectConfig::Instance().ConfigGet("digital", priorityInConfig);
            break;
          case XbrotherSpotType::SControl:
            CollectConfig::Instance().ConfigGet("control", priorityInConfig);
            break;
          case XbrotherSpotType::SAlarm:
            CollectConfig::Instance().ConfigGet("alarm", priorityInConfig);
            break;
          case XbrotherSpotType::SConfig:
            CollectConfig::Instance().ConfigGet("config", priorityInConfig);
            break;
          default:
            priorityInConfig = "1";
            break;
        }

        try {
          priority = std::stoi(priorityInConfig);
        } catch (const std::exception& e) {
          Error("default priority config is wrong! set priority 1");
          priority = 1;
        }
        if (priority == 0) {
          priority = 1;
        }

        if (cmd->priority_ == 0) {
          cmd->priority_ = priority;
        }

        commnds.push_back(agent_.commnds_[cmdIdx + i]);
      }
    }
  }
  //排序 优先级高在前
  std::sort(commnds.begin(), commnds.end(), [](std::shared_ptr<ICommand> p1, std::shared_ptr<ICommand> p2) {
    auto cmd1 = std::dynamic_pointer_cast<Command>(p1);
    auto cmd2 = std::dynamic_pointer_cast<Command>(p2);
    return cmd1->priority_ < cmd2->priority_;
  });
  //确定每个命令在优先级内的分组
  {
    /*
    先按照优先级分队列，然后根据优先级数再对队列内分组，例如优先级为5则队列内有5个组，用采集index%优先级决定每轮采集队列中的哪个组的命令。
    priority:   1        2          3        4          5
              ------   -------   -------   -------    -------
              |cmd1|   |cmd6 |   |cmd11|   |cmd16|    |cmd21|
              |cmd2|   |cmd7 |   |cmd12|   |cmd17|    -------
              |cmd3|   |cmd8 |   -------   -------    |cmd22|
              |cmd4|   -------   |cmd13|   |cmd18|    -------
              |cmd5|   |cmd9 |   |cmd14|   -------    |cmd23|
              -------  |cmd10|   -------   |cmd19|    -------
                       -------   |cmd15|   -------    |cmd24|
                                           |cmd20|    -------
                                           -------    |cmd25|

    */
    std::unordered_map<int, std::vector<std::shared_ptr<ICommand>>> priorityMap;
    //按优先级分队列
    for (int i = 0; i < cmdNum; i++) {
      auto cmd = std::dynamic_pointer_cast<Command>(agent_.commnds_[cmdIdx + i]);
      if (priorityMap.find(cmd->priority_) == priorityMap.end()) {
        std::vector<std::shared_ptr<ICommand>> vec{agent_.commnds_[cmdIdx + i]};
        priorityMap.emplace(cmd->priority_, vec);
      } else {
        priorityMap[cmd->priority_].push_back(agent_.commnds_[cmdIdx + i]);
      }
    }

    //在每个优先级的队列中分组，优先级为10就有10个组，然后确定每条命令在队列中的组号
    for (auto& kv : priorityMap) {
      int groupNums;  //组的数量
      int groupSize;  //组的大小
      groupNums = kv.first;
      if (groupNums < 1) continue;

      if (kv.second.size() > groupNums) {
        groupSize = (kv.second.size() % groupNums) == 0 ? (kv.second.size() / groupNums) : (kv.second.size() / groupNums + 1);
      } else {
        groupSize = 1;
      }

      // groupSize = kv.second.size() > groupNums? kv.second.size() / groupNums + 1 : 1;
      int sizePos = 0;     //组内索引，单位：单个命令
      int groupIndex = 0;  //组索引，单位：组
      for (int i = 0; i < kv.second.size(); i++) {
        auto cmd = std::dynamic_pointer_cast<Command>(kv.second[i]);
        if (sizePos == groupSize) {
          sizePos = 0;
          ++groupIndex;
        }
        cmd->group_in_priority_ = groupIndex;
        Debug("cmd :{},group_in_priority_:{},priority_:{},list.size():{}", i + 1, cmd->group_in_priority_, groupNums, kv.second.size());
        ++sizePos;
      }
    }
  }
  return 0;
}

void SchedulerWorker::bind_thread_to_cpu(pthread_t thread, int cpu_id) {
  try
  {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);         // 清空CPU集合
    CPU_SET(cpu_id, &cpuset);  // 将指定CPU加入集合

    // 设置线程亲和性
    int ret = pthread_setaffinity_np(thread, sizeof(cpu_set_t), &cpuset);
    if (ret != 0) {
      Error("fail to pthread_setaffinity_np");
    } else {
      Info("success to set thread on cpu {}", cpu_id);
    }
  }
  catch(const std::exception& e)
  {
    Error("fail to bind thread to cpu:{}", e.what());
  }
  catch(...)
  {
    Error("fail to bind thread to cpu");
  }
}
bool SchedulerWorker::IsSerialTransfer() const {
  std::unordered_map<std::string, std::string> params;
  xbrother::util::SplitStringToMap(agent_.paramLine_, ";", "=", params);
  auto it = params.find("transfer");
  return it != params.end() && it->second == "ComTransfer";
}

void SchedulerWorker::EnsureWatchdogRegistered() {
  if (!IsSerialTransfer()) return;

  bool expected = false;
  if (watchdog_registered_.compare_exchange_strong(expected, true)) {
    CollectThreadWatchdogCenter::Instance().Register(this);
  }
}

void SchedulerWorker::WatchdogScan() {
  if (!IsSerialTransfer()) return;
  if (disposed_.load() || watchdog_paused_.load()) return;

  int active = concurrency_.load();
  int64_t now = NowMs();
  for (int id = 0; id < active && id < static_cast<int>(worker_runtime_.size()); ++id) {
    auto& rt = worker_runtime_[id];
    WorkerRunState state = rt.state.load();

    if (state == WorkerRunState::Running ||
        state == WorkerRunState::Starting) {
      int nativeTid = rt.native_tid.load();
      if (nativeTid > 0 && !IsNativeThreadAlive(nativeTid)) {
        if (MarkMissingThreadExited(id, nativeTid)) {
          Error("collect thread watchdog detected missing native thread, "
                "worker:{}, id:{}, tid:{}, mark exited for restart",
                static_cast<void*>(this), id, nativeTid);
        }
        state = rt.state.load();
      }
    }

    if (state == WorkerRunState::Exited) {
      RestartThread(id, "worker exited");
      continue;
    }

    if (state != WorkerRunState::Running && state != WorkerRunState::Starting) {
      continue;
    }

    uint curExec = collect_thread_parm_[id].execnum_.load();
    uint prevExec = rt.last_execnum.load();
    int64_t lastActive = rt.last_active_ms.load();

    if (curExec != prevExec) {
      rt.last_execnum.store(curExec);
      rt.last_active_ms.store(now);
      rt.interrupt_requested.store(false);
      rt.last_interrupt_ms.store(0);
      rt.interrupt_attempts.store(0);
      rt.interrupt_failure_reported.store(false);
      continue;
    }

    int64_t idleMs = now - lastActive;
    if (idleMs < watchdog_stall_ms_) {
      continue;
    }

    int attempts = rt.interrupt_attempts.load();
    std::string transferParam = CopyTransferParam(id);
    if (attempts >= watchdog_max_interrupt_attempts_) {
      if (!rt.interrupt_failure_reported.exchange(true)) {
        Error("collect thread watchdog failed to wake stalled thread after {} "
              "interrupt attempts, worker:{}, id:{}, tid:{}, idle_ms:{}, "
              "cmd_idx:{}, cmd_num:{}, transfer:{}",
              attempts, static_cast<void*>(this), id, rt.native_tid.load(),
              idleMs, collect_thread_parm_[id].cmdindex_.load(),
              collect_thread_parm_[id].cmdnum_.load(), transferParam);
      }
      continue;
    }

    if (attempts == 0) {
      Warn("collect thread watchdog detected stall, interrupt attempt:{}/{}, "
           "worker:{}, id:{}, tid:{}, idle_ms:{}, cmd_idx:{}, cmd_num:{}, "
           "transfer:{}",
           attempts + 1, watchdog_max_interrupt_attempts_,
           static_cast<void*>(this), id, rt.native_tid.load(), idleMs,
           collect_thread_parm_[id].cmdindex_.load(),
           collect_thread_parm_[id].cmdnum_.load(), transferParam);
      CloseStalledTransfer(id);
      rt.interrupt_requested.store(true);
      rt.interrupt_attempts.store(attempts + 1);
      rt.last_interrupt_ms.store(now);
      rt.last_active_ms.store(now);
      continue;
    }

    int64_t lastInterrupt = rt.last_interrupt_ms.load();
    if (lastInterrupt != 0 &&
        now - lastInterrupt < watchdog_restart_cooldown_ms_) {
      continue;
    }

    Error("collect thread still stalled after interrupt, re-issue attempt:{}/{}, "
          "worker:{}, id:{}, tid:{}, idle_ms:{}, transfer:{}",
          attempts + 1, watchdog_max_interrupt_attempts_,
          static_cast<void*>(this), id, rt.native_tid.load(), idleMs,
          transferParam);
    CloseStalledTransfer(id);
    rt.interrupt_attempts.store(attempts + 1);
    rt.last_interrupt_ms.store(now);
    rt.last_active_ms.store(now);
  }
}

void SchedulerWorker::StartWorkerThread(int id, const std::string& transferParam,
                                        int cmdIdx, int cmdNum) {
  if (id < 0 || id >= static_cast<int>(threads_.size())) return;

  collect_thread_parm_[id] = CollectThreadParm(0, cmdIdx, cmdNum);
  collect_thread_parm_[id].done_.store(false);
  {
    std::lock_guard<std::mutex> lock(mtx_runtime_);
    worker_runtime_[id].transfer_param = transferParam;
    worker_runtime_[id].transfer.reset();
  }

  auto& rt = worker_runtime_[id];
  rt.last_execnum.store(0);
  rt.last_active_ms.store(NowMs());
  rt.last_interrupt_ms.store(0);
  rt.native_tid.store(0);
  rt.interrupt_attempts.store(0);
  rt.interrupt_requested.store(false);
  rt.interrupt_failure_reported.store(false);
  rt.normal_stop_requested.store(false);
  rt.state.store(WorkerRunState::Starting);

  int cpuCount = num_cpus_av_.load();
  if (cpuCount < 1) cpuCount = 1;
  int cpuId = cpu_index_.fetch_add(1) % cpuCount;

  std::thread trd = std::thread(
      [this, id, transferParam, cmdIdx, cmdNum, cpuId]() {
        struct ThreadExitGuard {
          SchedulerWorker* worker;
          int id;
          ~ThreadExitGuard() { worker->MarkThreadExited(id); }
        } exit_guard{this, id};

        MarkThreadStarted(id);
        try {
          bind_thread_to_cpu(pthread_self(), cpuId);
          this->Work(id, transferParam, cmdIdx, cmdNum);
        } catch (const std::exception& e) {
          Error("collect thread terminated by exception:{}", e.what());
        } catch (...) {
          Error("collect thread terminated by unknown exception");
        }
      });
  threads_[id] = std::move(trd);
}

bool SchedulerWorker::RestartThread(int id, const std::string& reason) {
  if (!IsSerialTransfer()) return false;
  if (id < 0 || id >= static_cast<int>(threads_.size())) return false;
  if (disposed_.load() || watchdog_paused_.load()) return false;

  std::lock_guard<std::mutex> lock(mtx_thread_);
  if (id >= concurrency_.load()) return false;

  auto& rt = worker_runtime_[id];
  if (rt.state.load() != WorkerRunState::Exited) return false;

  int64_t now = NowMs();
  int64_t lastRestart = rt.last_restart_ms.load();
  if (lastRestart != 0 &&
      now - lastRestart < watchdog_restart_cooldown_ms_) {
    return false;
  }

  rt.state.store(WorkerRunState::Restarting);
  if (threads_[id].joinable()) {
    JoinWorkerThread(id, threads_[id], CopyTransferParam(id));
  }

  int cmdIdx = collect_thread_parm_[id].cmdindex_.load();
  int cmdNum = collect_thread_parm_[id].cmdnum_.load();
  std::string transferParam = CopyTransferParam(id);
  if (transferParam.empty()) {
    transferParam = agent_.paramLine_;
  }

  rt.last_restart_ms.store(now);
  rt.restart_count.fetch_add(1);
  Error("restart collect thread, worker:{}, id:{}, reason:{}, cmd_idx:{}, "
        "cmd_num:{}, restart_count:{}, transfer:{}",
        static_cast<void*>(this), id, reason, cmdIdx, cmdNum,
        rt.restart_count.load(), transferParam);

  StartWorkerThread(id, transferParam, cmdIdx, cmdNum);
  return true;
}

void SchedulerWorker::MarkThreadStarted(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  auto& rt = worker_runtime_[id];
  rt.native_tid.store(current_native_tid());
  rt.state.store(WorkerRunState::Running);
}

void SchedulerWorker::MarkThreadHeartbeat(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  auto& rt = worker_runtime_[id];
  rt.last_active_ms.store(NowMs());
  rt.last_execnum.store(collect_thread_parm_[id].execnum_.load());

  int attempts = rt.interrupt_attempts.exchange(0);
  if (attempts > 0) {
    Info("collect thread recovered after watchdog interrupt, worker:{}, id:{}, "
         "tid:{}, attempts:{}",
         static_cast<void*>(this), id, rt.native_tid.load(), attempts);
  }
  rt.last_interrupt_ms.store(0);
  rt.interrupt_requested.store(false);
  rt.interrupt_failure_reported.store(false);
}

void SchedulerWorker::MarkThreadExited(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;

  // Work/异常路径统一经 ThreadExitGuard 到达此处，在真正 thread 退出前先置 done_
  collect_thread_parm_[id].done_.store(true);

  auto& rt = worker_runtime_[id];
  rt.native_tid.store(0);
  rt.last_interrupt_ms.store(0);
  rt.interrupt_attempts.store(0);
  rt.interrupt_requested.store(false);
  rt.interrupt_failure_reported.store(false);

  {
    std::lock_guard<std::mutex> lock(mtx_runtime_);
    rt.transfer.reset();
  }

  bool shouldRestart = !disposed_.load() &&
                       !rt.normal_stop_requested.load() &&
                       id < concurrency_.load();
  rt.state.store(shouldRestart ? WorkerRunState::Exited
                               : WorkerRunState::Idle);
}

bool SchedulerWorker::MarkMissingThreadExited(int id, int nativeTid) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return false;

  auto& rt = worker_runtime_[id];
  if (nativeTid <= 0 || rt.native_tid.load() != nativeTid) return false;

  WorkerRunState state = rt.state.load();
  while (state == WorkerRunState::Running ||
         state == WorkerRunState::Starting) {
    if (rt.state.compare_exchange_weak(state, WorkerRunState::Exited)) {
      int expectedTid = nativeTid;
      rt.native_tid.compare_exchange_strong(expectedTid, 0);
      rt.last_interrupt_ms.store(0);
      rt.interrupt_attempts.store(0);
      rt.interrupt_requested.store(false);
      rt.interrupt_failure_reported.store(false);
      {
        std::lock_guard<std::mutex> lock(mtx_runtime_);
        rt.transfer.reset();
      }
      return true;
    }
  }
  return false;
}

bool SchedulerWorker::IsNativeThreadAlive(int nativeTid) const {
  if (nativeTid <= 0) return false;

  errno = 0;
  long rc = syscall(SYS_tgkill, getpid(), nativeTid, 0);
  if (rc == 0) return true;
  return errno != ESRCH;
}

void SchedulerWorker::BindTransfer(
    int id, const std::shared_ptr<xbrother::transfer::ITransfer>& transfer,
    const std::string& transferParam) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  std::lock_guard<std::mutex> lock(mtx_runtime_);
  worker_runtime_[id].transfer = transfer;
  worker_runtime_[id].transfer_param = transferParam;
}

void SchedulerWorker::CloseStalledTransfer(int id) {
  if (!IsSerialTransfer()) return;
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;

  std::shared_ptr<xbrother::transfer::ITransfer> transfer;
  std::string transferParam;
  {
    std::lock_guard<std::mutex> lock(mtx_runtime_);
    transfer = worker_runtime_[id].transfer.lock();
    transferParam = worker_runtime_[id].transfer_param;
  }

  if (transfer == nullptr) {
    Warn("collect thread watchdog close transfer skipped, worker:{}, id:{}, "
         "transfer is null, param:{}",
         static_cast<void*>(this), id, transferParam);
    return;
  }

  Warn("collect thread watchdog interrupt transfer, worker:{}, id:{}, transfer:{}",
       static_cast<void*>(this), id, transferParam);
  // 通过 eventfd 唤醒阻塞在 poll 上的采集线程，而不是从看门狗线程直接 close()
  // 同一个 fd：在 Linux 上 close() 无法唤醒另一线程中已阻塞的 poll，且会引入
  // fd 复用竞态。被唤醒后采集线程会从 receive 返回并回到主循环，execnum 推进，
  // 看门狗即可观测到恢复；真正的 fd 关闭交由 transfer 析构时完成。
  transfer->Reset("cancel");
}

void SchedulerWorker::ResetActiveTransfers(const std::string& state) {
  int active = concurrency_.load();
  for (int id = 0; id < active &&
                   id < static_cast<int>(worker_runtime_.size()); ++id) {
    std::shared_ptr<xbrother::transfer::ITransfer> transfer;
    {
      std::lock_guard<std::mutex> lock(mtx_runtime_);
      transfer = worker_runtime_[id].transfer.lock();
    }
    if (transfer == nullptr) continue;
    transfer->Reset(state);
    if (state == "cancel") {
      transfer->Send(nullptr, 0);
    }
  }
}

void SchedulerWorker::CloseAllTransfers(const std::string& reason) {
  if (!IsSerialTransfer()) return;
  int active = concurrency_.load();
  for (int id = 0; id < active &&
                   id < static_cast<int>(worker_runtime_.size()); ++id) {
    Debug("close collect transfer, worker:{}, id:{}, reason:{}",
          static_cast<void*>(this), id, reason);
    CloseStalledTransfer(id);
  }
}

std::string SchedulerWorker::CopyTransferParam(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return "";
  std::lock_guard<std::mutex> lock(mtx_runtime_);
  return worker_runtime_[id].transfer_param;
}

int64_t SchedulerWorker::NowMs() const {
  auto now = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
}

int SchedulerWorker::LoadConfigInt(const std::string& key,
                                   int defaultValue) const {
  std::string value;
  if (CollectConfig::Instance().ConfigGet(key, value) != 0 || value.empty()) {
    return defaultValue;
  }

  try {
    int parsed = std::stoi(value);
    return parsed > 0 ? parsed : defaultValue;
  } catch (const std::exception& e) {
    Warn("invalid collect watchdog config {}, value:{}, use default:{}", key,
         value, defaultValue);
  } catch (...) {
    Warn("invalid collect watchdog config {}, value:{}, use default:{}", key,
         value, defaultValue);
  }
  return defaultValue;
}

void SchedulerWorker::JoinWorkerThread(int id, std::thread& th,
                                       const std::string& transferParam) {
  if (!th.joinable()) return;

  // 先轮询 done_ 最多 kJoinWarnTimeoutMs；超时仅告警，随后仍 join 等待
  // （不做 detach / 强制取消，线程可能持有共享对象）。
  const int64_t deadline = NowMs() + kJoinWarnTimeoutMs;
  while (!collect_thread_parm_[id].done_.load()) {
    if (NowMs() >= deadline) {
      Error("collect thread join timeout {}ms, still waiting (no detach), "
            "worker:{}, id:{}, cmd_idx:{}, cmd_num:{}, transfer:{}",
            kJoinWarnTimeoutMs, static_cast<void*>(this), id,
            collect_thread_parm_[id].cmdindex_.load(),
            collect_thread_parm_[id].cmdnum_.load(), transferParam);
      break;
    }
    monotonic_sleep_ms(kHeartbeatPollMs);
  }

  th.join();
}

void SchedulerWorker::CleanupJoinedWorker(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  worker_runtime_[id].native_tid.store(0);
  worker_runtime_[id].state.store(WorkerRunState::Idle);
  {
    std::lock_guard<std::mutex> runtime_lock(mtx_runtime_);
    worker_runtime_[id].transfer.reset();
    worker_runtime_[id].transfer_param.clear();
  }
}

void SchedulerWorker::EnsureHeartbeatMonitorStarted() {
  bool expected = false;
  if (!monit_started_.compare_exchange_strong(expected, true)) {
    return;
  }
  stopMonit_.store(false);
  monit_thread_ = std::thread([this]() { HeartbeatMonitorLoop(); });
}

void SchedulerWorker::HeartbeatMonitorLoop() {
  // 每 60s 快照一次 execnum_；连续 5 个周期不变且未 done 则告警（约 5 分钟）
  // 短周期 sleep 轮询 stopMonit_，避免析构阻塞一整段 60s。
  std::array<uint, 1000> last_exec{};
  std::array<int, 1000> stall_periods{};
  last_exec.fill(0);
  stall_periods.fill(0);

  int elapsed_ms = 0;
  while (!stopMonit_.load() && !disposed_.load()) {
    monotonic_sleep_ms(kHeartbeatPollMs);
    elapsed_ms += kHeartbeatPollMs;
    if (elapsed_ms < kHeartbeatPeriodMs) {
      continue;
    }
    elapsed_ms = 0;

    const int active = concurrency_.load();
    for (int id = 0; id < active && id < static_cast<int>(last_exec.size());
         ++id) {
      if (collect_thread_parm_[id].done_.load()) {
        stall_periods[id] = 0;
        last_exec[id] = collect_thread_parm_[id].execnum_.load();
        continue;
      }
      const uint cur = collect_thread_parm_[id].execnum_.load();
      if (cur != last_exec[id]) {
        last_exec[id] = cur;
        stall_periods[id] = 0;
        continue;
      }
      ++stall_periods[id];
      if (stall_periods[id] >= kHeartbeatStallPeriods) {
        Error("collect thread heartbeat stalled for ~{} min, worker:{}, id:{}, "
              "cmd_idx:{}, cmd_num:{}, execnum:{}, transfer:{}",
              (kHeartbeatPeriodMs * kHeartbeatStallPeriods) / 60000,
              static_cast<void*>(this), id,
              collect_thread_parm_[id].cmdindex_.load(),
              collect_thread_parm_[id].cmdnum_.load(), cur,
              CopyTransferParam(id));
        // 仅告警，重置计数避免每个周期刷屏；线程恢复后会因 execnum 变化清零
        stall_periods[id] = 0;
      }
    }
    // 超出 concurrency_ 的槽位清零，避免缩容后再扩容误报
    for (int id = active; id < static_cast<int>(stall_periods.size()); ++id) {
      stall_periods[id] = 0;
    }
  }
}
