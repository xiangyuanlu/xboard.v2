# 串口 SchedulerWorker 单例通信线程狗实现方案

## 0. 审查后的最终执行边界

1. 当前项目代码中不存在任何通信线程狗，本方案是新增设计，不是对既有 watchdog 的改造。
2. 本轮只对 `transfer_param` 中 `transfer=ComTransfer` 的 `SchedulerWorker` 生效；非串口 worker 不注册、不扫描、不关闭 transfer、不重启线程。
3. “每个 SchedulerWorker 一条 watchdog”仅作为对比方案，不是当前项目已有方案。
4. 单例中心仍然只允许一条 `collect_wd` 线程，但它扫描的是已注册的串口 worker 集合。
5. 代码实现必须提供 `SchedulerWorker::IsSerialTransfer()` 或等价判断，所有注册、扫描、重启入口都先检查该条件。
6. 后续阶段再评估 TCP/UDP 等其他 transfer，本轮不得扩大范围。
7. 后文任何伪代码如果与本节冲突，以本节和“0.1 必须修正的实现约束”为准。

## 0.1 必须修正的实现约束

1. watchdog 中心不能只用 `std::set<SchedulerWorker*>` 加 `erase()` 反注册。必须为每个 worker 维护 `registered` 和 `active_scans`，`Unregister()` 设置 `registered=false` 后等待 `active_scans==0` 再返回，避免 watchdog 已复制裸指针后 worker 析构导致悬空访问。
2. 当前 `SchedulerWorker` 持有 `AbstractAgent& agent_`，不建议把中心 registry 改成 `weak_ptr<SchedulerWorker>`，否则 watchdog 提升 `shared_ptr` 可能让 worker 生命周期超过 agent，引入 `agent_` 引用悬空。
3. `WorkerRuntime::transfer` 和 `transfer_param` 必须由 `mtx_runtime_` 保护。普通 `std::weak_ptr` 对象本身不能和赋值并发 `lock()`；`std::string` 也不能无锁并发读写。
4. `SchedulerWorker` 析构顺序必须是：`disposed_=true`、`watchdog_paused_=true`，关闭所有串口 transfer，反注册并等待当前扫描结束，最后 `concurrency_=0` 并 join 采集线程。
5. 只有状态机明确为 `WorkerRunState::Exited` 的槽位才能 join 并重启。心跳停滞但旧线程未退出时，只能关闭 `ComTransfer` 并告警，不能创建替补线程。
6. `collect_thread_parm_` 必须从 150 改成 1000，和 `threads_` 保持一致；`Concurrency()` 必须保留空命令列表除零保护。
7. 时间间隔建议使用 `std::chrono::steady_clock`，不要使用 `system_clock` 计算心跳停滞和重启冷却。


## 1. 背景

当前项目代码中还不存在线程狗实现。通用南向采集线程由 `SchedulerWorker` 管理：一个 `AbstractAgent` 持有一个 `SchedulerWorker`，一个 `SchedulerWorker` 按 `concurrency` 创建多个通信采集线程，线程入口为：

```cpp
int SchedulerWorker::Work(int id, const std::string& tranferParam,
                          int cmdIdx, int cmdNum)
```

此前讨论过的备选方案是在每个 `SchedulerWorker` 内部创建一条 watchdog 线程，由该 watchdog 扫描本 worker 下的采集线程。该方案可解决线程丢失恢复问题，但如果现场存在很多不同通信参数的 agent，会出现多个 `SchedulerWorker`，从而出现多条 watchdog 线程。

为进一步控制线程数量，本方案改为进程级单例：

```text
xboard.v2 进程
  └─ CollectThreadWatchdogCenter 仅 1 条 watchdog 线程
       ├─ 扫描 SchedulerWorker A
       ├─ 扫描 SchedulerWorker B
       └─ 扫描 SchedulerWorker C
```

本次落地范围只覆盖使用串口通信的 `SchedulerWorker`，也就是 `transfer_param` 中 `transfer=ComTransfer` 的 worker。无论有多少串口采集线程、多少串口 `SchedulerWorker`，进程内都只有一条通信线程狗线程。TCP、UDP、SNMP Trap、IEC61850 等非串口采集路径不在本轮启用范围内。

## 2. 需求

### 2.1 功能需求

1. 进程内只允许存在一条通信线程狗线程。
2. 每个使用 `ComTransfer` 的串口 `SchedulerWorker` 启动采集时向线程狗中心注册，销毁时安全反注册。
3. 线程狗中心只扫描已注册的串口 `SchedulerWorker` 通信线程状态。
4. 串口通信线程异常退出后，必须由所属 `SchedulerWorker` 按原线程槽位重启。
5. 串口通信线程心跳长时间不变时，必须记录告警，并尝试通过关闭 `ComTransfer` 打断阻塞 IO。
6. 正常停采、设备删除、模板更新、`Reset()`、析构等正常生命周期不能误判为线程丢失。
7. 重启动作必须遵守 `concurrency_` 限制，不允许越拉越多。
8. 同一个线程槽位不能在旧线程未退出时创建替补线程。
9. watchdog 扫描和 worker 扩缩容之间必须线程安全。

### 2.2 非功能需求

1. watchdog 中心为 C++17 可用的轻量单例，不引入额外依赖。
2. `SchedulerWorker` 保持线程创建、join、重启的所有权，watchdog 中心只做调度扫描。
3. 不使用 `pthread_cancel` 或其他不安全强杀机制。
4. 改动范围尽量集中在 `drivers/foundation/src`。
5. 默认配置可运行，配置缺失时不影响启动。

## 3. 现状与问题分析

### 3.1 当前线程结构

现有结构：

```text
AbstractAgent
  └─ SchedulerWorker
       ├─ std::array<std::thread, 1000> threads_
       ├─ concurrency_
       └─ collect_thread_parm_[id].execnum_
```

`SchedulerWorker::Work()` 中已经存在心跳雏形：

```cpp
++collect_thread_parm_[id].execnum_;
```

但该心跳目前没有监控方。线程一旦退出，`std::thread` 仍然 `joinable()`，但没有逻辑 join 并重建。

### 3.2 不能让每个串口通信线程都带 watchdog

如果按“每个串口通信线程一条 watchdog”实现，线程数量会从：

```text
N 条采集线程
```

变成：

```text
N 条采集线程 + N 条 watchdog 线程
```

这会明显放大线程数量，不适合长期运行的嵌入式设备。

### 3.3 每个串口 SchedulerWorker 一条 watchdog 的不足

如果按“每个串口 `SchedulerWorker` 一条 watchdog”实现，线程数量为：

```text
N 条采集线程 + M 条 watchdog 线程
```

其中 `M` 是 `SchedulerWorker` 数量。`M` 通常小于采集线程数量，但现场如果存在大量不同 `transfer_param`，仍会增加不少常驻线程。

本方案进一步收敛为：

```text
N 条采集线程 + 1 条 watchdog 线程
```

## 4. 总体方案

新增进程级单例 `CollectThreadWatchdogCenter`：

```text
CollectThreadWatchdogCenter
  ├─ Instance()
  ├─ Register(SchedulerWorker*)
  ├─ Unregister(SchedulerWorker*)
  ├─ Start()
  ├─ Stop()
  └─ WatchdogLoop()
```

`SchedulerWorker` 提供给 watchdog 中心的内部接口：

```text
WatchdogScan()
RestartThread(id, reason)
CloseStalledTransfer(id)
GetWatchdogSnapshot()
```

职责划分：

| 模块 | 职责 |
|---|---|
| `CollectThreadWatchdogCenter` | 持有全局唯一 watchdog 线程，定时扫描已注册串口 worker |
| `SchedulerWorker` | 管理本 worker 的采集线程、心跳、transfer、重启 |
| `Work()` | 更新心跳，登记运行状态，绑定 transfer |
| `ITransfer` | 提供 `Close()` 打断阻塞 IO 的能力 |

## 5. 文件与编译改动

新增文件：

```text
drivers/foundation/src/collect_thread_watchdog.h
drivers/foundation/src/collect_thread_watchdog.cpp
```

修改文件：

```text
drivers/foundation/src/scheduler_worker.h
drivers/foundation/src/scheduler_worker.cpp
drivers/foundation/CMakeLists.txt
```

CMake 增加：

```cmake
"src/collect_thread_watchdog.cpp"
```

## 6. 具体实现

### 6.1 新增 collect_thread_watchdog.h

文件：`drivers/foundation/src/collect_thread_watchdog.h`

```cpp
#pragma once

#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>

class SchedulerWorker;

class CollectThreadWatchdogCenter {
 public:
  static CollectThreadWatchdogCenter& Instance();

  void Register(SchedulerWorker* worker);
  void Unregister(SchedulerWorker* worker);

  void Start();
  void Stop();

 private:
  CollectThreadWatchdogCenter();
  ~CollectThreadWatchdogCenter();
  CollectThreadWatchdogCenter(const CollectThreadWatchdogCenter&) = delete;
  CollectThreadWatchdogCenter& operator=(const CollectThreadWatchdogCenter&) = delete;

  void WatchdogLoop();
  int LoadConfigInt(const std::string& key, int defaultValue) const;

 private:
  std::mutex mtx_workers_;
  struct WorkerEntry {
    bool registered = true;
    int active_scans = 0;
  };
  std::condition_variable cv_workers_;
  std::map<SchedulerWorker*, WorkerEntry> workers_;
  std::thread thread_;
  std::atomic<bool> running_{false};
  std::atomic<bool> stop_{false};
  int check_interval_ms_{5000};
};
```

说明：

- 中心只保存 `SchedulerWorker*`，不持有所有权。
- `SchedulerWorker` 析构前必须 `Unregister(this)`，避免悬空指针。
- `Start()` 使用 CAS 保证全进程只启动一条线程。

### 6.2 新增 collect_thread_watchdog.cpp

文件：`drivers/foundation/src/collect_thread_watchdog.cpp`

```cpp
#include "collect_thread_watchdog.h"

#include <chrono>

#include "config/collect_config.h"
#include "log/log.h"
#include "scheduler_worker.h"

CollectThreadWatchdogCenter& CollectThreadWatchdogCenter::Instance() {
  static CollectThreadWatchdogCenter center;
  return center;
}

CollectThreadWatchdogCenter::CollectThreadWatchdogCenter() {
  check_interval_ms_ =
      LoadConfigInt("collect_thread_watchdog_check_interval_ms", 5000);
}

CollectThreadWatchdogCenter::~CollectThreadWatchdogCenter() { Stop(); }

void CollectThreadWatchdogCenter::Register(SchedulerWorker* worker) {
  if (worker == nullptr) return;
  {
    std::lock_guard<std::mutex> lock(mtx_workers_);
    workers_[worker].registered = true;
  }
  Start();
}

void CollectThreadWatchdogCenter::Unregister(SchedulerWorker* worker) {
  if (worker == nullptr) return;
  std::unique_lock<std::mutex> lock(mtx_workers_);
  auto it = workers_.find(worker);
  if (it == workers_.end()) return;
  it->second.registered = false;
  cv_workers_.wait(lock, [this, worker]() {
    auto found = workers_.find(worker);
    return found == workers_.end() || found->second.active_scans == 0;
  });
  workers_.erase(worker);
}

void CollectThreadWatchdogCenter::Start() {
  bool expected = false;
  if (!running_.compare_exchange_strong(expected, true)) {
    return;
  }

  stop_.store(false);
  thread_ = std::thread([this]() { WatchdogLoop(); });
}

void CollectThreadWatchdogCenter::Stop() {
  stop_.store(true);
  if (thread_.joinable()) {
    thread_.join();
  }
  running_.store(false);
}

void CollectThreadWatchdogCenter::WatchdogLoop() {
  pthread_setname_np(pthread_self(), "collect_wd");
  Info("collect thread watchdog center started, check_interval_ms:{}",
       check_interval_ms_);

  while (!stop_.load()) {
    std::this_thread::sleep_for(
        std::chrono::milliseconds(check_interval_ms_));

    std::vector<SchedulerWorker*> workers;
    {
      std::lock_guard<std::mutex> lock(mtx_workers_);
      for (auto& kv : workers_) {
        if (!kv.second.registered) continue;
        ++kv.second.active_scans;
        workers.push_back(kv.first);
      }
    }

    for (auto* worker : workers) {
      if (worker != nullptr) {
        worker->WatchdogScan();
      }
    }

    {
      std::lock_guard<std::mutex> lock(mtx_workers_);
      for (auto* worker : workers) {
        auto it = workers_.find(worker);
        if (it != workers_.end() && it->second.active_scans > 0) {
          --it->second.active_scans;
        }
      }
      cv_workers_.notify_all();
    }
  }

  Info("collect thread watchdog center stopped");
}

int CollectThreadWatchdogCenter::LoadConfigInt(const std::string& key,
                                               int defaultValue) const {
  std::string value;
  if (CollectConfig::Instance().ConfigGet(key, value) != 0) {
    return defaultValue;
  }

  try {
    int parsed = std::stoi(value);
    return parsed > 0 ? parsed : defaultValue;
  } catch (const std::exception&) {
    return defaultValue;
  }
}
```

说明：

- `WatchdogLoop()` 先复制 worker 指针列表，再释放中心锁后调用 `worker->WatchdogScan()`，避免中心锁和 worker 锁互相嵌套。
- 如果所有串口 worker 都反注册，中心线程仍可保持 sleep；也可以后续优化成空列表超过一定时间自动退出。

### 6.3 修改 scheduler_worker.h

文件：`drivers/foundation/src/scheduler_worker.h`

新增 include：

```cpp
#include <chrono>
```

新增 friend：

```cpp
class CollectThreadWatchdogCenter;

class SchedulerWorker {
  friend class AbstractAgent;
  friend class CollectThreadWatchdogCenter;
```

新增内部方法：

```cpp
  bool IsSerialTransfer() const;
  void WatchdogScan();
  void StartWorkerThread(int id, const std::string& transferParam,
                         int cmdIdx, int cmdNum);
  bool RestartThread(int id, const std::string& reason);
  void MarkThreadHeartbeat(int id);
  void MarkThreadExited(int id);
  void BindTransfer(
      int id,
      const std::shared_ptr<xbrother::transfer::ITransfer>& transfer);
  void CloseStalledTransfer(int id);
  int64_t NowMs() const;
  int LoadConfigInt(const std::string& key, int defaultValue) const;
```

`IsSerialTransfer()` 必须解析 `agent_.paramLine_` 或启动线程时保存的 `transferParam`，确认 `transfer` 字段等于 `ComTransfer`。不要用简单 `find("ComTransfer")` 作为最终判断，避免参数值或其他文本误命中。

串口范围控制要求：

- `Concurrency(num)` 在 `num > 0` 且 `!IsSerialTransfer()` 时不注册 watchdog，只保留现有线程创建逻辑。
- `Register(this)` 只能发生在串口 worker 上。
- `WatchdogScan()` 开头再次检查 `IsSerialTransfer()`，非串口直接返回。
- `RestartThread()` 和 `CloseStalledTransfer()` 开头也要检查 `IsSerialTransfer()`。

新增运行态：

```cpp
  enum class WorkerRunState : int {
    Idle = 0,
    Starting,
    Running,
    Exited,
    Restarting
  };

  struct WorkerRuntime {
    std::atomic<WorkerRunState> state{WorkerRunState::Idle};
    std::atomic<uint> last_execnum{0};
    std::atomic<int64_t> last_active_ms{0};
    std::atomic<int64_t> last_restart_ms{0};
    std::atomic<int> restart_count{0};
    std::atomic<bool> interrupt_requested{false};
    std::string transfer_param;  // protected by mtx_runtime_
    std::weak_ptr<xbrother::transfer::ITransfer> transfer;  // protected by mtx_runtime_
  };

  std::array<CollectThreadParm, 1000> collect_thread_parm_;
  std::array<WorkerRuntime, 1000> worker_runtime_;
  std::mutex mtx_runtime_;
  std::atomic<bool> watchdog_paused_{false};
  int watchdog_stall_ms_{30000};
  int watchdog_restart_cooldown_ms_{60000};
```

删除或不再使用：

```cpp
std::atomic<bool> stopMonit_ = false;
```

并修正：

```cpp
std::array<CollectThreadParm, 150> collect_thread_parm_;
```

为：

```cpp
std::array<CollectThreadParm, 1000> collect_thread_parm_;
```

### 6.4 修改 SchedulerWorker 构造与析构

文件：`drivers/foundation/src/scheduler_worker.cpp`

新增 include：

```cpp
#include "collect_thread_watchdog.h"
```

构造函数：

```cpp
SchedulerWorker::SchedulerWorker(AbstractAgent& agent) : agent_(agent) {
  cpu_index_.store(0);
  num_cpus_av_.store(sysconf(_SC_NPROCESSORS_ONLN));
  num_cpus_av_.store(num_cpus_av_ > 2 ? 2 : 1);

  watchdog_stall_ms_ =
      LoadConfigInt("collect_thread_watchdog_stall_ms", 30000);
  watchdog_restart_cooldown_ms_ =
      LoadConfigInt("collect_thread_watchdog_restart_cooldown_ms", 60000);

  if (IsSerialTransfer()) {
    CollectThreadWatchdogCenter::Instance().Register(this);
  }
}
```

析构函数：

```cpp
SchedulerWorker::~SchedulerWorker() {
  CollectThreadWatchdogCenter::Instance().Unregister(this);

  disposed_ = true;
  {
    std::lock_guard<std::mutex> lock(mtx_thread_);
    watchdog_paused_.store(true);
    concurrency_.store(0);
    for (auto& rt : worker_runtime_) {
      rt.state.store(WorkerRunState::Idle);
    }
    for (auto& thread : threads_) {
      if (thread.joinable()) {
        thread.join();
      }
    }
  }
}
```

说明：

- 析构先反注册，保证中心不会再扫描该 worker。
- 再停止内部线程，避免释放中被 watchdog 并发进入。

### 6.5 修改 Concurrency()

关键点：

- 扩缩容期间 `watchdog_paused_=true`。
- 创建线程统一走 `StartWorkerThread()`。
- 不再由 `SchedulerWorker` 自己启动 watchdog 线程。
- 防止 `agent_.commnds_.size()==0` 时除零。

建议实现：

```cpp
int SchedulerWorker::Concurrency(int num) {
  if (num < 0 || num > threads_.size()) return -1;

  std::lock_guard<std::mutex> lock(mtx_thread_);
  if (num == concurrency_.load()) return 0;

  watchdog_paused_.store(true);

  int index = concurrency_.load();
  if (num > index) {
    if (agent_.commnds_.empty()) {
      concurrency_.store(0);
      watchdog_paused_.store(false);
      return 0;
    }

    int processes = num;
    if (agent_.commnds_.size() < num) {
      processes = agent_.commnds_.size();
    }
    concurrency_.store(processes);

    int cmdTrdNum = agent_.commnds_.size() / concurrency_.load();

    for (; index < processes; ++index, ++cpu_index_) {
      if (threads_[index].joinable()) {
        threads_[index].join();
      }

      int cmdIdx = index * cmdTrdNum;
      int cmdNum = cmdTrdNum;
      if (index == processes - 1) {
        cmdNum = agent_.commnds_.size() - cmdIdx;
      }

      StartWorkerThread(index, agent_.paramLine_, cmdIdx, cmdNum);
    }
    Info("start {} threads", processes);
  } else {
    Info("start join collect thread....");
    concurrency_.store(num);
    for (; num < index; ++num) {
      worker_runtime_[num].state.store(WorkerRunState::Idle);
      if (threads_[num].joinable()) {
        threads_[num].join();
      }
    }
    Info("join collect thread success, index {}, num {}", index, num);
  }

  watchdog_paused_.store(false);
  return 0;
}
```

### 6.6 新增 StartWorkerThread()

```cpp
void SchedulerWorker::StartWorkerThread(int id, const std::string& transferParam,
                                        int cmdIdx, int cmdNum) {
  collect_thread_parm_[id] = CollectThreadParm(0, cmdIdx, cmdNum);

  auto& rt = worker_runtime_[id];
  rt.transfer_param = transferParam;
  rt.last_execnum.store(0);
  rt.last_active_ms.store(NowMs());
  rt.interrupt_requested.store(false);
  rt.state.store(WorkerRunState::Starting);

  std::thread trd = std::thread([this, id, transferParam, cmdIdx, cmdNum]() {
    bind_thread_to_cpu(pthread_self(), cpu_index_ % num_cpus_av_);
    this->Work(id, transferParam, cmdIdx, cmdNum);
  });
  threads_[id] = std::move(trd);
}
```

### 6.7 修改 Work()

在 `Work()` 入口加入退出保护：

```cpp
int SchedulerWorker::Work(int id, const std::string& tranferParam,
                          int cmdIdx, int cmdNum) {
  auto exitGuard = std::shared_ptr<void>(nullptr, [this, id](auto*) {
    MarkThreadExited(id);
  });

  worker_runtime_[id].state.store(WorkerRunState::Running);
  MarkThreadHeartbeat(id);

  // existing logic...
}
```

创建 transfer 后绑定：

```cpp
std::shared_ptr<xbrother::transfer::ITransfer> transfer(
    transPtr,
    [](xbrother::transfer::ITransfer* trans) {
      xbrother::transfer::Destory(trans);
    });
BindTransfer(id, transfer);
```

每次 `execnum_` 递增后刷新心跳：

```cpp
++collect_thread_parm_[id].execnum_;
MarkThreadHeartbeat(id);
```

建议至少覆盖以下位置：

- 外层 `for(;;)` 开始。
- 命令循环每次执行前。
- 命令循环结束后。
- SOE 命令执行前。

### 6.8 SchedulerWorker::WatchdogScan()

该函数由单例中心线程调用，负责扫描本串口 worker 所有活跃线程；非 `ComTransfer` worker 即使被误注册也必须直接返回。

```cpp
void SchedulerWorker::WatchdogScan() {
  if (!IsSerialTransfer()) {
    return;
  }

  if (disposed_.load() || watchdog_paused_.load()) {
    return;
  }

  int active = concurrency_.load();
  if (active <= 0) {
    return;
  }

  int64_t now = NowMs();
  for (int id = 0; id < active; ++id) {
    auto& rt = worker_runtime_[id];
    auto state = rt.state.load();

    if (state == WorkerRunState::Exited) {
      RestartThread(id, "worker exited");
      continue;
    }

    if (state != WorkerRunState::Running &&
        state != WorkerRunState::Starting) {
      continue;
    }

    uint curExec = collect_thread_parm_[id].execnum_.load();
    uint prevExec = rt.last_execnum.load();
    int64_t lastActive = rt.last_active_ms.load();

    if (curExec != prevExec) {
      rt.last_execnum.store(curExec);
      rt.last_active_ms.store(now);
      rt.interrupt_requested.store(false);
      continue;
    }

    int64_t idleMs = now - lastActive;
    if (idleMs < watchdog_stall_ms_) {
      continue;
    }

    Warn("collect thread watchdog detected stall, worker:{}, id:{}, "
         "idle_ms:{}, cmd_idx:{}, cmd_num:{}, transfer:{}",
         static_cast<void*>(this), id, idleMs,
         collect_thread_parm_[id].cmdindex_.load(),
         collect_thread_parm_[id].cmdnum_.load(), rt.transfer_param);

    if (!rt.interrupt_requested.exchange(true)) {
      CloseStalledTransfer(id);
      rt.last_active_ms.store(now);
      continue;
    }

    int64_t lastRestart = rt.last_restart_ms.load();
    if (now - lastRestart < watchdog_restart_cooldown_ms_) {
      continue;
    }

    Error("collect thread id:{} is still blocked after transfer close, "
          "skip unsafe forced restart, worker:{}, transfer:{}",
          id, static_cast<void*>(this), rt.transfer_param);
    rt.last_restart_ms.store(now);
  }
}
```

说明：

- `WatchdogScan()` 不持有中心锁。
- 对于 `Exited` 状态，调用 `RestartThread()`。
- 对于停滞状态，先 `CloseStalledTransfer()`，不直接新建替补线程。

### 6.9 精准重启 RestartThread()

```cpp
bool SchedulerWorker::RestartThread(int id, const std::string& reason) {
  if (id < 0 || id >= concurrency_.load()) return false;
  if (disposed_.load() || watchdog_paused_.load()) return false;

  std::lock_guard<std::mutex> lock(mtx_thread_);

  if (id >= concurrency_.load()) return false;

  auto& rt = worker_runtime_[id];
  int64_t now = NowMs();
  if (now - rt.last_restart_ms.load() < watchdog_restart_cooldown_ms_) {
    return false;
  }

  rt.state.store(WorkerRunState::Restarting);

  if (threads_[id].joinable()) {
    threads_[id].join();
  }

  int cmdIdx = collect_thread_parm_[id].cmdindex_.load();
  int cmdNum = collect_thread_parm_[id].cmdnum_.load();
  std::string transferParam =
      rt.transfer_param.empty() ? agent_.paramLine_ : rt.transfer_param;

  rt.last_restart_ms.store(now);
  rt.restart_count.fetch_add(1);

  Error("restart collect thread, worker:{}, id:{}, reason:{}, cmd_idx:{}, "
        "cmd_num:{}, restart_count:{}, transfer:{}",
        static_cast<void*>(this), id, reason, cmdIdx, cmdNum,
        rt.restart_count.load(), transferParam);

  StartWorkerThread(id, transferParam, cmdIdx, cmdNum);
  return true;
}
```

### 6.10 打断阻塞 IO

```cpp
void SchedulerWorker::BindTransfer(
    int id,
    const std::shared_ptr<xbrother::transfer::ITransfer>& transfer) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  std::lock_guard<std::mutex> lock(mtx_runtime_);
  worker_runtime_[id].transfer = transfer;
}

void SchedulerWorker::CloseStalledTransfer(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;

  auto transfer = worker_runtime_[id].transfer.lock();
  if (transfer == nullptr) {
    Warn("collect thread id:{} has no transfer to close, worker:{}",
         id, static_cast<void*>(this));
    return;
  }

  Warn("collect thread watchdog close transfer, worker:{}, id:{}, transfer:{}",
       static_cast<void*>(this), id, worker_runtime_[id].transfer_param);
  transfer->Close();
}
```

### 6.11 工具函数

```cpp
void SchedulerWorker::MarkThreadHeartbeat(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;
  worker_runtime_[id].last_active_ms.store(NowMs());
  worker_runtime_[id].last_execnum.store(
      collect_thread_parm_[id].execnum_.load());
}

void SchedulerWorker::MarkThreadExited(int id) {
  if (id < 0 || id >= static_cast<int>(worker_runtime_.size())) return;

  auto& rt = worker_runtime_[id];
  rt.transfer.reset();
  if (!disposed_.load() && id < concurrency_.load()) {
    rt.state.store(WorkerRunState::Exited);
  } else {
    rt.state.store(WorkerRunState::Idle);
  }
}

int64_t SchedulerWorker::NowMs() const {
  auto now = std::chrono::steady_clock::now();
  return std::chrono::time_point_cast<std::chrono::milliseconds>(now)
      .time_since_epoch()
      .count();
}

int SchedulerWorker::LoadConfigInt(const std::string& key,
                                   int defaultValue) const {
  std::string value;
  if (CollectConfig::Instance().ConfigGet(key, value) != 0) {
    return defaultValue;
  }

  try {
    int parsed = std::stoi(value);
    return parsed > 0 ? parsed : defaultValue;
  } catch (const std::exception&) {
    return defaultValue;
  }
}
```

## 7. 配置项

### 7.1 配置文件位置

本配置不放在 `agents.json`。`agents.json` 只是采集插件索引，不能承载 watchdog 运行参数。

新增可选配置应放在采集服务配置 `collect.json` 的 `agent_manager` 段下，并同步对应环境配置：

```text
xboard.v2/configs/collect.json
xboard.v2/configs/collect_ke.json
xboard.v2/configs/config_json.h
```

其中：

- `configs/collect.json` 是普通运行环境默认采集配置。
- `configs/collect_ke.json` 是 KE/嵌入式运行环境默认采集配置。
- `configs/config_json.h` 内置了默认 JSON 字符串，首次生成配置或配置缺失时会作为默认内容，需要同步更新。

配置示例，添加到 `agent_manager` 对象中：

```json
{
  "agent_manager": {
    "collect_thread_watchdog_check_interval_ms": "5000",
    "collect_thread_watchdog_stall_ms": "30000",
    "collect_thread_watchdog_restart_cooldown_ms": "60000"
  }
}
```

### 7.2 配置结构体改动

文件：`internal/pkg/config/collectconf.h`

在 `AgentMgrConf` 中新增字段：

```cpp
std::string collect_thread_watchdog_check_interval_ms;
std::string collect_thread_watchdog_stall_ms;
std::string collect_thread_watchdog_restart_cooldown_ms;
```

并加入 `AgentMgrConf::XPACK(...)`，否则 `collect.json` 中的字段不会反序列化到 `cfg_->agent_manager`。

### 7.3 配置透传改动

文件：`internal/app/collect/collect_app.cc`

`CollectApp::GetCollectConfig()` 负责把 `CollectConf::agent_manager` 中的配置透传给各驱动插件。需要新增：

```cpp
config.emplace("collect_thread_watchdog_check_interval_ms",
               cfg_->agent_manager.collect_thread_watchdog_check_interval_ms);
config.emplace("collect_thread_watchdog_stall_ms",
               cfg_->agent_manager.collect_thread_watchdog_stall_ms);
config.emplace("collect_thread_watchdog_restart_cooldown_ms",
               cfg_->agent_manager.collect_thread_watchdog_restart_cooldown_ms);
```

驱动初始化时已有如下链路：

```text
collect.json / collect_ke.json
  -> CollectConf::agent_manager
  -> CollectApp::GetCollectConfig(config)
  -> driver Init() 中 CollectConfig::Instance().ConfigSet(config)
  -> foundation 中 CollectConfig::Instance().ConfigGet(key, value)
```

因此如果只修改 JSON、不修改 `AgentMgrConf` 和 `GetCollectConfig()`，`SchedulerWorker` / `CollectThreadWatchdogCenter` 仍然取不到配置，只会使用代码默认值。

### 7.4 配置项说明

| 配置 | 默认值 | 生效位置 |
|---|---:|---|
| `collect_thread_watchdog_check_interval_ms` | 5000 | 单例中心扫描周期 |
| `collect_thread_watchdog_stall_ms` | 30000 | 串口 worker 判断线程心跳停滞阈值 |
| `collect_thread_watchdog_restart_cooldown_ms` | 60000 | 单个串口线程槽位最短重启间隔 |

阈值建议：

- `stall_ms >= ComTransfer timeout * retry_times * 3`
- `stall_ms >= 最大 limit_interval * 2`
- 最小不低于 30000ms，避免弱网、慢串口设备或慢采集周期误判。

配置缺失、为空、非数字或小于等于 0 时，代码必须使用上表默认值，不影响启动。

## 8. 约束与风险

### 8.1 单例中心不能持有 worker 所有权

`CollectThreadWatchdogCenter` 保存的是裸指针，不持有 `SchedulerWorker` 生命周期。仅“复制 worker 列表再释放中心锁”不能保证安全，因为 `Unregister()` 后 watchdog 线程手里的本地副本仍可能指向正在析构的 worker。

最终实现必须采用注册表状态：

- 每个 worker 记录 `registered` 和 `active_scans`。
- watchdog 选中 worker 扫描前递增 `active_scans`，扫描后递减并通知等待者。
- `Unregister(worker)` 先设置 `registered=false`，阻止新一轮扫描选中它，再等待 `active_scans==0`，最后删除注册项。
- `SchedulerWorker` 析构必须先设置 `disposed_=true` 和 `watchdog_paused_=true`，再执行 `Unregister(this)`，确保等待期间不会发生重启。

否则存在悬空指针和析构期间误重启风险。

### 8.2 C++ 线程不能安全强杀

`std::thread` 不能安全 kill。对已退出线程可以 `join()` 并重启；对卡死线程，只能尝试 `transfer->Close()` 打断 IO。

明确禁止：

- `pthread_cancel`
- `pthread_kill` 试图终止线程
- 旧线程未退出时强行创建同槽位替补线程

### 8.3 `ITransfer::Close()` 打断能力不确定

需要验证：

- `ComTransfer` / `WzSerialPort` 关闭 fd 后阻塞读写能否返回。

如果不能打断，需要后续补充 `ITransfer::Interrupt()`。

### 8.4 WatchdogScan 与 Concurrency 并发

`Concurrency()` 修改 `threads_`、`concurrency_`、`collect_thread_parm_`。扫描期间若并发执行扩缩容，会误判或读到半更新状态。

因此：

- `Concurrency()` 开始时 `watchdog_paused_=true`。
- `Concurrency()` 结束时 `watchdog_paused_=false`。
- `WatchdogScan()` 检测到 paused 直接返回。

### 8.5 心跳粒度不足

心跳在 `Work()` 外层更新。如果 `Exec()` 内部耗时很长，watchdog 会认为线程停滞。需要通过合理阈值规避。

长期优化：

- 在 `CommandExecutor::Exec()` 内记录当前阶段。
- 在 `ITransfer::Send/Recv` 前后记录 IO 阶段。

### 8.6 空命令列表

现有 `Concurrency()` 在 `agent_.commnds_.size()==0` 时可能除零。单例 watchdog 不解决这个问题，方案中顺手加保护。

SOE-only 设备是否需要单线程启动，要单独确认业务规则。

## 9. 测试验证方案

### 9.1 编译验证

目标：

- `foundation` 编译通过。
- `collect_thread_watchdog.cpp` 被 CMake 编译。
- 依赖 `drivers::foundation` 的典型驱动能链接。

建议命令：

```bash
cmake --build <build-dir> --target foundation
cmake --build <build-dir> --target modbus_driver
cmake --build <build-dir> --target snmp_driver
```

### 9.2 单例线程数验证

步骤：

1. 构造多个 `transfer=ComTransfer` 的不同串口参数，使进程内生成多个串口 `SchedulerWorker`。
2. 每个串口 worker 配置多个 `concurrency`。
3. 查看线程名。

命令：

```bash
ps -T -p $(pidof xboard.v2)
```

期望：

- `collect_wd` 只有 1 条。
- `collect` 线程数量等于各串口 worker 并发数之和。
- 非串口 worker 不会注册到本 watchdog，watchdog 线程数不随串口通信线程数量增长。

### 9.3 正常采集不误判

步骤：

1. 配置使用 `ComTransfer` 的串口设备正常采集。
2. 运行 10 分钟。

期望：

- 无 `detected stall`。
- 无 `restart collect thread`。
- 测点正常上送。

### 9.4 停止采集不误判

步骤：

1. 正常采集后调用 `StopBoardCollect`。
2. 保持停止采集 5 分钟。

期望：

- watchdog 不重启线程。
- 线程心跳仍有进展。
- 不出现误告警。

### 9.5 线程主动退出自动拉起

步骤：

1. 增加临时测试开关，让某个 `Work(id)` 运行一段时间后 `return 0`。
2. 观察日志。

期望：

- `WatchdogScan()` 发现 `WorkerRunState::Exited`。
- `RestartThread(id, "worker exited")` 被调用。
- 只重启对应 id。
- `collect_wd` 仍只有 1 条。

### 9.6 通信阻塞打断

步骤：

1. 构造 transfer 在 `Recv()` 中阻塞超过 `stall_ms`。
2. watchdog 调用 `CloseStalledTransfer(id)`。

期望：

- 日志出现 `detected stall`。
- 日志出现 `close transfer`。
- 如果 `Close()` 能打断 IO，旧线程退出后被重启。
- 如果不能打断 IO，只记录严重告警，不创建重复采集线程。

### 9.7 Reset/更新/删除设备

步骤：

1. 正常采集。
2. 执行设备更新、删除、模板更新。

期望：

- `watchdog_paused_` 生效。
- 正常线程退出不被误判。
- 重建后的线程恢复扫描。

### 9.8 多 worker 精准恢复

步骤：

1. 创建 worker A、B、C。
2. 只让 worker B 的 thread 1 退出。

期望：

- 单例中心扫描到所有已注册串口 worker。
- 只有 worker B 的 thread 1 被重启。
- worker A/C 不受影响。

### 9.9 长稳验证

运行 24 小时，记录：

- `collect_wd` 是否始终只有 1 条。
- watchdog 重启次数。
- fd/socket 是否泄漏。
- 内存是否增长。
- 采集成功率是否稳定。
- 北向实时值是否连续。

## 10. 日志与可观测性

建议日志：

```text
Info  collect thread watchdog center started, check_interval_ms:5000
Warn  collect thread watchdog detected stall, worker:0x..., id:2, idle_ms:35000, cmd_idx:20, cmd_num:8, transfer:...
Warn  collect thread watchdog close transfer, worker:0x..., id:2, transfer:...
Error restart collect thread, worker:0x..., id:2, reason:worker exited, cmd_idx:20, cmd_num:8, restart_count:1
Error collect thread id:2 is still blocked after transfer close, skip unsafe forced restart, worker:0x...
```

后续可增加 debug RPC：

```json
{
  "watchdog_thread": 1,
  "workers": [
    {
      "addr": "0x...",
      "concurrency": 4,
      "threads": [
        {
          "id": 0,
          "state": "Running",
          "execnum": 12345,
          "restart_count": 0
        }
      ]
    }
  ]
}
```

## 11. 分阶段落地建议

### 第一阶段：单例扫描 + 已退出线程重启

- 新增 `CollectThreadWatchdogCenter`。
- `SchedulerWorker` 注册/反注册。
- `Work()` 记录状态。
- 已退出线程自动重启。

### 第二阶段：心跳停滞识别 + Close 打断

- 增加 `transfer` 绑定。
- 心跳停滞时调用 `transfer->Close()`。
- 保守处理仍未退出的线程。

### 第三阶段：完善串口 transfer 中断能力

- 本轮只验证并修复 `ComTransfer` / `WzSerialPort` Close 打断行为。
- TCP/UDP 中断能力留到后续阶段，不纳入本轮修改。
- 必要时新增 `ITransfer::Interrupt()`，但本轮调用方仍只对串口 worker 启用。

### 第四阶段：可观测性

- 增加 watchdog 状态查询接口。
- 统计重启次数、卡死次数、最后异常原因。

## 12. 结论

单例通信线程狗方案把 watchdog 线程数量固定为 1 条，但本轮只允许 `transfer=ComTransfer` 的串口 `SchedulerWorker` 注册到 `CollectThreadWatchdogCenter`，由中心线程扫描并回调串口 worker 做精准恢复。

该方案相比“每个串口 SchedulerWorker 一条 watchdog”的备选方案更节省线程资源；相比“每个串口通信线程一条 watchdog”更能避免线程数量膨胀。恢复动作仍由 `SchedulerWorker` 执行，保持原有线程所有权边界清晰，且不会突破 `concurrency_` 限制。本轮不得扩大到 TCP、UDP、SNMP Trap、IEC61850 等非串口路径。
