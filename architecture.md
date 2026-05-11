# XBoard v2 架构深度分析文档

> 本文档由多个并行子 agent 对 `D:/project/cpp/xboard.v2` 源码做只读递归分析后合并而成，**覆盖实际代码而非产品宣传口径**，并在每一章末尾给出"已识别的设计问题"清单（带 `file:line` 锚点，便于读者核对）。如与仓库根早期文档（Sonnet 4 版本的 `xboard-architecture.md`）不一致，以本文为准。
>
> 交叉参考：`bug.txt`、`north/bug.txt`、`drivers/modbus/代码分析.md`、`drivers/modbus/代码分析2.md`（详见 §9）。

## 目录

- §1 项目概述与顶层拓扑
- §2 采集链路核心（CollectApp + drivers/foundation）
- §3 驱动插件层（drivers/*）
- §4 北向通信层（north/*）
- §5 应用层与进程治理（internal/app + appmgr + cmd）
- §6 共享基础设施（pkg/ + internal/pkg 横切）
- §7 部署、第三方依赖与全局反模式
- §8 设计问题汇总矩阵
- §9 既有文档导航

---

## 1. 项目概述与顶层拓扑

### 1.1 项目定位

XBoard v2 是一个 C++17 的工业网关/数据采集中台：南向对接多协议工业设备（Modbus/IEC 104/IEC 61850/SNMP/HTTP 等），北向对接上层系统（MQTT/NATS/IEC 61850 Server/SNMP Agent/CTCC/HNEP/FTP 等），中间有测点值管理、事件/告警、策略引擎、时序库、Web API。核心特征是**插件化**（驱动 `.so`、北向 `.so`、应用 `app.so`）与**可裁剪的多进程/单进程部署**。

### 1.2 仓库组织（核实过的）

```
xboard.v2/
├── cmd/                # 可执行入口：实际 CMake 只编译 cmd/xboard/ → xboard.v2
├── internal/           # 业务逻辑
│   ├── appmgr/         # AppManager（拓扑排序 + dlopen app.so）
│   ├── app/            # collect / north / process / strategy / tsdb / api / event / watchdog / grpc
│   └── pkg/            # broker / queue / processor / proto / config / env / mdbx / platform / util
├── drivers/            # 南向协议插件
│   ├── foundation/     # AbstractAgent / SchedulerWorker / Command / Spot / SpotValueManager
│   └── {modbus,iec104new,iec61850,snmp,http,virtual,universe,iio,lecs,santak,localos,iec104,assets}
├── north/              # 北向插件（mqtt/nats/iec61850/snmp/bnorth/common/util）
├── pkg/                # 纯 C++ 可被主程序 + 插件共用的库
│   └── {boarddef,cmdbapi,error,iotransfer,shared_resource,template,util,misc}
├── syswatch/           # 独立可执行：多进程监管者
├── xwatchdog/          # 独立可执行：内核硬件看门狗
├── xmonit/             # 独立可执行：监控 syswatch
├── configs/            # 运行期 JSON 配置 + xtemplate 协议模板
├── cmake/              # 第三方库的 FindXxx/include 模块
├── third_party/        # 大量依赖库源码内嵌（见 §7.3）
├── test/ examples/ doc/ init/ scripts/ tools/
├── KE_BUILD/ KE_BUILD_XPK/  # 外部打包体系，被 .cursorignore 屏蔽
└── CMakeLists.txt      # 顶层仅 add_subdirectory: internal/cmd/drivers/north/syswatch/xwatchdog/xmonit
```

### 1.3 顶层执行拓扑（单进程形态为主）

```mermaid
flowchart TD
    subgraph host["物理机/容器"]
        XM["Xmonit 进程 (监控 syswatch)"]
        XW["xwatchdog 进程 (/dev/watchdog)"]
        SW["syswatch 进程 (子进程监管)"]
        XB["xboard.v2 主进程"]
        XM -. 启停 .-> SW
        SW -. 拉起 .-> XB
        XW -. 喂狗 .-> KERN[(内核看门狗)]
    end
    subgraph xb["xboard.v2 内部（AppManager）"]
        direction LR
        PROC[process]
        COL[collect]
        NOR[north]
        EVT[event]
        STR[strategy]
        TSB[tsdb]
        API[api]
        GRPC[grpc 可选]
        COL -->|Publish| PROC
        PROC -->|Subscribe| NOR
        PROC -->|Subscribe| EVT
        PROC -->|Subscribe| TSB
        EVT --> TSB
        API -->|GetAppByName| COL
        API --> NOR
        STR -.SpotCache.-> COL
    end
```

**关键事实**（与部分旧文档不符，需订正）：

- **多进程模式在 CMake 层实际上未被启用**：`cmd/CMakeLists.txt` 仅 `add_executable(xboard.v2)`，`cmd/api`、`cmd/collect`、`cmd/north`、`cmd/strategy`、`cmd/tsdb` 下虽然都有 `main.cpp`，但**不会被编译为独立可执行文件**；它们是"历史/备用入口"或由外部 `KE_BUILD` 构建系统挑选。
- 跨进程 IPC 的 `GrpcApp` 网关**更像是"RPC 贴到本进程 app"的同进程转调**，真正跨机器 RPC 需要部署者自行起 client。
- "NATS 是 app 间总线"是常见误解：NATS 在本仓库里**仅作北向协议**（`north/nats/`），**不是** core app 间通用总线。
- **`internal/app/grpc/` 没有 CMakeLists**，也没被 `internal/app/CMakeLists.txt` `add_subdirectory`，与 `grpc_app.h` 的存在矛盾，属于**未并入主构建图**的死代码/半成品。

详见 §5。

---

## 2. 采集链路核心（Collect + foundation）

### 2.1 模块职责与文件映射

| 模块 | 文件 | 职责 |
|------|------|------|
| 采集应用 | `internal/app/collect/collect_app.cc`、`collect_app.h` | `CollectApp`：CMDB 拉设备、`addBoard`/`initAddBoard`、`PushValue` 入 process、HTTP/gRPC 查询、遥控 `Control` |
| Agent 薄封装 | `internal/app/collect/agent_impl.{cc,h}` | `Agent`：函数指针表，转发到各协议 `.so` |
| 南向 DataTransit | `internal/app/collect/south_datatransit_impl.cpp` | `SouthDataTransitLocal`：`std::call_once` 挂 `ISouthPlatform`，`PushValue`/`Control` 回调 `CollectApp` |
| Modbus 驱动入口 | `drivers/modbus/modbus.cpp` | `InitDrv`、`AddBoard`、`GetValue`、`Control`；注册 `SpotValueManager` 变更回调 |
| 板卡管理 | `drivers/foundation/src/board_manager.{cpp,h}` | `AddBoard` 构建 `Board`、写 `SpotValueManager` 初始测点 |
| Agent 聚合 | `drivers/foundation/src/agent_manager.cpp` | 按 `transfer_param` 匹配/新建 `AbstractAgent`，`SetCommandExecutor<PingpongCommandExecutor>` |
| 抽象 Agent | `drivers/foundation/src/abstract_agent.{cpp,h}` | 维护 `boards_`/`commnds_`，`Reset()` 重排线程与命令 |
| 调度线程 | `drivers/foundation/src/scheduler_worker.{cpp,h}` | `Concurrency`/`Work`：每线程一个 `ITransfer` + 轮询 `executor_->Exec` |
| 命令执行 | `drivers/foundation/src/command_executor.{cpp,h}` | `PingpongCommandExecutor::Do/Exec/PushValue`，`transfer.Send/Recv`，`SpotValueManager::AddValue` |
| 测点全局表 | `drivers/foundation/src/spot_value_manager.{cpp,h}` | `SpotValueManager` / `MetricManager`：测点值 map、指标 map、指标落盘线程 |
| 板与遥控 | `drivers/foundation/src/board.cpp` | `Board::Control`：`Clone` 写命令入队，`Command::Wait()` |
| Process 中介 | `internal/app/process/process_app.cc` | `Publish` → `processFunc` → 处理器 `Process` → `IQueue::Push` |
| 北向 | `internal/app/north/north_app.cc` | `SubscribeValue` → `processApp_->Subscribe` |
| TSDB | `internal/app/tsdb/tsdb_app.cc` | `processApp_->Subscribe` 测点队列，引擎落盘 |
| 抽象队列/处理器 | `internal/pkg/queue/queue.h`、`internal/pkg/broker/broker.h`、`internal/pkg/processor/processor.h` | `IQueue`、`IBroker::Publish`、`Process(std::string&, IBroker*)` |
| 板卡 schema | `pkg/boarddef/board_info.h`、`spot_value.h` | `BoardInfo`、`SpotValue` |
| Transfer 抽象 | `pkg/iotransfer/base/transfer.h`、`tcp/tcp_transfer.{h,cc}` | `ITransfer::Send/Recv/Reset`；TCP 客户端 |

### 2.2 关键类与接口

- **`CollectApp`** 实现 `ISouthPlatform`，持有 `IBroker* processApp_`、测点快照 `snapshotSpotValues_` 等（与驱动侧 `SpotValueManager` 并存为两套缓存——见 §2.7.1）。
- **`Agent`（插件）**：动态库导出 `InitDrv/AddBoard/...`；内部为 `BoardManager` + `AgentManager` + `AbstractAgent` + `PingpongCommandExecutor`。
- **`AbstractAgent`**：`boards_`、`commnds_`（读命令扁平列表）、`worker_`（`SchedulerWorker`）、`executor_`。
- **`PingpongCommandExecutor`**：`Do` 负责 `Send`/`Recv`/`unpack`；`Exec` 重试环 + `PushValue`；`PushValue` 调 `SpotValueManager::Instance().AddValue`。

`CommandStatus` 定义：

```15:30:drivers/foundation/src/command.h
enum CommandStatus
{
  kStatusUnkown = 0xff,    //未知状态
  kStatusOK = 0x00,        //执行成功，
  kStatusSkiped = 0x01,    //命令被跳过
  kStatusNoBoard = 0x02,   //命令board不存在
  kStatusSchedOut = 0x03,  //命令被更高优先级的命令抢占
  kStatusStop = 0x04,      //停止采集

  kStatusSendFail = 0x10,     //命令请求数据发送失败
  kStatusNoResponse = 0x11,   //没有回包
  kStatusResponseErr = 0x12,  //回包错误

  kStatusLimitOut = 0x0100,  //执行超限
  kStatusCancel = 0x120,        //cancel
};
```

Modbus 插件加载链：

```43:48:drivers/modbus/modbus.cpp
MODBUS_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  Info("Add board:{}", boardInfo.resource_id);
  std::shared_ptr<Board> board;
  auto res = BoardManager::Instance().AddBoard<ModbusCommandBuilder>(boardInfo, board);
  if (res < 0) return res;
  return AgentManager::Instance().AddBoard<AbstractAgent, PingpongCommandExecutor>(board);
}
```

`InitDrv` 注入平台回调：

```20:25:drivers/modbus/modbus.cpp
MODBUS_EXPORT int InitDrv(ISouthPlatform *pl) {
  SpotValueManager::Instance().AddSpotChangedHandler([pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
    if (pl != nullptr) {
      pl->PushValue(brdVal, spots);
    }
  });
```

### 2.3 Modbus TCP 完整收发闭环调用链

**线程标注**：`[主配置线程]` = `CollectApp` 的 `updateBoardFunc` 线程；`[采集线程]` = `SchedulerWorker::Work`；`[process 线程池]` = `ProcessApp::pool_`；`[TSDB/北向]` = 各 app 消费队列线程。

1. **配置加载 / AddBoard（主线程路径）**
   `CollectApp::initAddBoard` / `addBoard` → `constructBoardInfo` → `Agent::InitAddBoard` 或 `AddBoard`（插件）→ `BoardManager::AddBoard<ModbusCommandBuilder>`（构建 `read_commands_`、测点）→ `AgentManager::AddBoard<AbstractAgent, PingpongCommandExecutor>` → `AbstractAgent::AddBoard` → `Reset()` → `SchedulerWorker::Concurrency(threadNum_)`。

2. **一轮 TCP 读命令（采集线程）**
   `SchedulerWorker::Work` → `CreateTransfer(transfer_param)`（Modbus TCP 即 `TcpTransfer` + ip/port）→ `ProcessPriority` 排优先级 → 循环：
   - 可选 `GetControlCommand` + `executor_->Exec`（写）
   - `PingpongCommandExecutor::Exec` → `Do` → `transfer.Send(request)` → `transfer.Recv` 循环 → `command.response_->unpack()`（Modbus 帧完整性）→ 成功则 `Exec` 内 `PushValue(..., Normal)`。

3. **解析与测点更新**
   `PingpongCommandExecutor::PushValue`：`spot_parser_->Parse` → 组装 `SpotValue` → `SpotValueManager::AddValue`（更新全局 `spotValMap`）→ 若注册过 handler，则 `spotChangedHandler_` → `ISouthPlatform::PushValue`（即 `CollectApp::PushValue`）。

4. **进入 process / 北向 / TSDB**
   `CollectApp::PushValue`：`checkSpotValueIsSend`、可选 `processApp_->Publish`（protobuf 串或 `PUSHDIRECT` 模式）→ `ProcessApp::processFunc` → 处理器插件 `Process` → `IQueue::Push` → **北向** `NorthApp::SubscribeValue` / **TSDB** `TsdbApp::Init` 中 `Subscribe` 同一 topic 配置的队列消费。

```mermaid
flowchart LR
  subgraph main["[主配置线程] CollectApp"]
    A[initAddBoard / addBoard]
  end
  subgraph agent["AbstractAgent + AgentManager"]
    B[AddBoard / Reset]
  end
  subgraph worker["[采集线程] SchedulerWorker::Work"]
    C[CreateTransfer]
    D[PingpongCommandExecutor::Exec / Do]
    E[transfer.Send / Recv]
  end
  subgraph val["SpotValueManager"]
    F[AddValue + SpotChangedHandler]
  end
  subgraph plat["CollectApp::PushValue"]
    G[Publish -> ProcessApp]
  end
  A --> B --> C --> D --> E --> D
  D --> F --> G
```

### 2.4 数据流（采集值 → 消费者）

1. 驱动线程：`PingpongCommandExecutor::PushValue` → `SpotValueManager::AddValue`（并触发回调）

   ```179:181:drivers/foundation/src/command_executor.cpp
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
   ```
2. 回调（Modbus `InitDrv` 注册）：`pl->PushValue(brdVal, spots)` → `CollectApp::PushValue`（过滤、取代、`snapshotSpotValues_`）→ `processApp_->Publish(cfg_->publish.valueTopic, ...)`（见 `collect_app.cc` 约 1593–1704 行，`#ifndef PUSHDIRECT` 分支序列化 `PushValueReq`）。
3. `ProcessApp::Publish` → 线程池 `processFunc` → 配置在队列上的 **processor 插件** `Process` → 数据入 `IQueue`。
4. **北向**：`NorthApp::SubscribeValue` → `processApp_->Subscribe`，从队列取数后由北向插件上送（详见 §4）。
5. **TSDB**：`TsdbApp::Init` 中 `processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue_)`，后续由 tsdb 侧消费队列并调用 `TsdbEngineHelper` 的 leveldb 存储引擎。

### 2.5 控制指令流（api/north → device）

1. HTTP/gRPC：`CollectApp::PostControl` → `CollectApp::Control` → 解析 `spot_id` 得 `boardID` → `findAgentByResourceID` → `Agent::Control`（插件）→ **Modbus** `Control` → `BoardManager::GetBoard` → `Board::Control`。

   ```911:935:internal/app/collect/collect_app.cc
int CollectApp::Control(const std::string& spot_id, const std::string& value) {
  ...
  auto agent = findAgentByResourceID(boardID);
  ...
  int ret = agent->Control(boardID, spot_id, value);
   ```
2. `Board::Control`：`Clone` 写命令 → `write_commands_.push_back` → `Command::Wait()` 阻塞等待执行结果。

   ```187:217:drivers/foundation/src/board.cpp
int Board::Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  ...
      write_commands_.push_back(cmdNew);
    ...
      return (cmd->Wait() & 0xff);
   ```
3. **采集线程**中：`AbstractAgent::GetControlCommand` 从各 `board->write_commands_` 取队头 → `executor_->Exec(*cmdWr, *transfer)` → `PingpongCommandExecutor::Do` 对 **WriteCommand** 同样 `Send`/`Recv`（`PushValue` 对写命令直接 return 0，不推测点）。

### 2.6 线程模型与同步机制

| 机制 | 说明 |
|------|------|
| **采集线程** | `SchedulerWorker`：`std::array<std::thread,1000> threads_`；`Concurrency(n)` 创建/join；`Work` 内 `for(;;)` 轮询；Linux 上 `pthread_setaffinity_np` 绑核 |
| **Transfer** | 每采集线程独占一个 `ITransfer` 实例；`Concurrency(0)` 时 `transfer_->Reset("cancel")` + `Send(nullptr,0)` 唤醒阻塞 `Recv`（见 `scheduler_worker.cpp:62-70`） |
| **AbstractAgent** | `mtx_boards_` 保护 `boards_`；`Reset()` 中遍历 `boards_` **未持锁**（见 §2.7.7） |
| **Pingpong** | `board.status_.CfgNum_` 为重试次数来源；`WaitPrevCmd`/`WaitThisCmd` 用 `waitQ_` + `HasControlCommand` 实现读周期内让路给写；`Exec` 已加 `try/catch`（较旧版本已修复） |
| **SpotValueManager** | 全局 `std::shared_mutex mtxValMap`；`MetricManager` 另单例，写指标 `unique_lock`，读 `shared_lock`；指标持久化 `detach` 线程每小时写 `/xbrother/data/log/metrics.json` |
| **CollectApp** | `snapshotLock_`、`devToSpotsLock_`、`resToAgentLock_` 等；`collect_main_thread_` 跑 CMDB 与设备任务队列 |
| **ProcessApp** | 线程池/协程池异步执行 `processFunc`；`pushLock_` 全局限流入队 |

**LIBGO**：`collect_app.cc` 中可选协程与 `co_sched`；未定义 `LIBGO` 时为 `std::thread` + `std::list` 任务队列。

### 2.7 已识别的设计问题

#### 2.7.1 `SpotValueManager` / `MetricManager` 仍是"全局大锁"
- **位置**：`drivers/foundation/src/spot_value_manager.h:34-41, 72-76`
- **现象**：当前仓库代码仍是**全局** `shared_mutex` + `unordered_map<string, SpotValue>`；`MetricManager` 的两级 map 是"resource_id → pair<BoardMetric, vector<OrderMetric>>"的**指标**结构，**不是**按设备分片的独立互斥量。若用户已在别的分支做了"设备级锁分片 + 两级 map"，本仓库尚未体现。
- **影响**：高并发采集下全局锁竞争；`snapshotSpotValues_` 与 `SpotValueManager` 双重缓存存在一致性风险。
- **建议**：按 `resource_id` 哈希分桶成 N 个 shard，每个 shard 一把锁 + 一个 `unordered_map`，并保证 `AddValue` 与 `SpotChangedHandler` 顺序。

#### 2.7.2 `PingpongCommandExecutor::Exec` 对空 `brd` 仍可能解引用
- **位置**：`drivers/foundation/src/command_executor.cpp:518-526, 624-636`
- **现象**：`auto brd = command.board_.lock();` 后直接 `brd->status_.CfgNum_`；末尾 `WaitThisCmd(*brd, ...)` 未判空。`Do` 内已返回 `kStatusNoBoard`，但异常路径或未走 `Do` 的假设不成立时 UB。
- **建议**：`if (!brd) return ...;` 贯穿 `Exec` 全程。

#### 2.7.3 `PushValue` 失败分支可能对空 `brd` 用 `break_off_value`
- **位置**：`drivers/foundation/src/command_executor.cpp:94-103`
- **现象**：`board_.lock()` 失败时未分支，`spot->lastValue_ = brd->break_off_value_` 直接使用。
- **建议**：加空指针保护。

#### 2.7.4 `collect_thread_parm_` 与 `threads_` 容量不一致（潜在越界）
- **位置**：`drivers/foundation/src/scheduler_worker.h:40, 74`；`scheduler_worker.cpp:108-110, 192`
- **现象**：`threads_` 长度 1000，`collect_thread_parm_` 仅 150；`id ≥ 150` 时 `collect_thread_parm_[id]` **越界** UB。
- **建议**：容量统一或改为 `std::vector` 按 `Concurrency(n)` 动态分配，并断言 `id < N`。

#### 2.7.5 每轮采集末尾的写命令 `Exec` 无 try/catch
- **位置**：`drivers/foundation/src/scheduler_worker.cpp:249-253`
- **现象**：内层循环已 `try/catch`（212–230 行），但循环结束后的 `GetControlCommand` + `Exec` 未包裹；与 `drivers/modbus/代码分析.md` 所述一致，仍然存在。
- **建议**：与内层对称加 `try/catch`。

#### 2.7.6 线程 lambda 异常日志文案仍误导
- **位置**：`drivers/foundation/src/scheduler_worker.cpp:91-105`
- **现象**：`catch` 统一打印 `fail to bind thread to cpu`，实际包含 `Work` 内异常。
- **建议**：拆分 `bind` 与 `Work` 的 try 块或修正字符串。

#### 2.7.7 `AbstractAgent::Reset` 无锁遍历 `boards_`
- **位置**：`drivers/foundation/src/abstract_agent.cpp:211-233`
- **现象**：`AddBoard`/`DelBoard` 使用 `mtx_boards_`，`Reset` 遍历/改 `Deleted`、重建 `commnds_` **未持锁**。
- **建议**：`Reset` 对 `boards_` 访问与 `AddBoard` 同锁顺序。

#### 2.7.8 `MetricManager` 持久化线程 `detach` + 无停止
- **位置**：`drivers/foundation/src/spot_value_manager.cpp:247-315`
- **现象**：`while(true) { sleep 1h; writeJson; }`，`detach()`；进程退出/热卸载时与静态析构竞态。
- **建议**：改 `join` 生命周期或加进程级 shutdown 标志。

#### 2.7.9 `CollectApp::PushValue` 中 `devToSpots_` 非原子读写
- **位置**：`internal/app/collect/collect_app.cc:1652-1658`
- **现象**：先无锁访问 `devToSpots_[bv.resource_id]`，再在锁内 `emplace`，与 `devToSpotsLock_` 约定不一致。
- **建议**：全程在 `devToSpotsLock_` 下访问。

#### 2.7.10 `PostUpdateProtocols` 赋值误写为比较
- **位置**：`internal/app/collect/collect_app.cc:1198-1202`
- **现象**：`if (k.second = agent)` 为**赋值**，逻辑错误。
- **建议**：改 `==`。

#### 2.7.11 SOE Lua 路径拼接顺序倒置
- **位置**：`drivers/foundation/src/scheduler_worker.cpp:261-275`
- **现象**：先拼 `"/xbrother/app/xtemplate/protocol/" + 空 lua_name`，再从 `reserved_fields` 取 `lua_name`，顺序颠倒（Modbus TCP 纯轮询场景可能不触发，但 SOE 板卡必然踩）。
- **建议**：先取 `lua_name` 再拼路径。

#### 2.7.12 `checkSpotValueIsSend` 快照读写混用锁
- **位置**：`internal/app/collect/collect_app.cc:2690-2745`
- **现象**：`snapshotSpotValues_.find` 在锁外，`insert` 在锁内，违反 `snapshotLock_` 语义。
- **建议**：统一锁保护全部访问。

### 2.8 对照 `drivers/modbus/代码分析{,2}.md` 的现状

| 文档中问题 | 当前代码状态 |
|----------|--------------|
| `SchedulerWorker::Concurrency(0)` 无法唤醒阻塞 `Recv` | **已部分修复**：`transfer_->Reset("cancel")` + `Send(nullptr,0)`（`scheduler_worker.cpp:62-70`）；`Do` 中 `sz==-2` → `kStatusCancel`（`command_executor.cpp:396-398`） |
| `PingpongCommandExecutor::Exec` 无 try/catch | **已修复**：`Exec` 内层 `try/catch`（`command_executor.cpp:528-549`） |
| `Work` 内 `Exec` 无 try/catch | **已修复**：主循环内包裹（`scheduler_worker.cpp:213-230`） |
| 线程 lambda 误导日志 | **仍存在**（见 §2.7.6） |
| 末尾写命令路径无 try/catch | **仍存在**（见 §2.7.5） |
| `Exec` 开头 `brd` 空指针 | **仍薄弱**：有 `try/catch` 但无 `brd` 判空（见 §2.7.2） |
| `Reset` 与 `boards_` 锁 | **仍存在**（见 §2.7.7） |

---

## 3. 驱动插件层（drivers/*）

### 3.1 插件加载约定与入口符号

**加载链（CollectApp 侧，非 AgentManager）：** `AgentPluginManager::initPlugin` 在 `conf->path == "local"` 时构造 `SoAgentPlugin`，`Load()` 里对 `plugin_path_ + "/" + cfg_->plugin` 做 `dlopen`；`CreateAgent` 对 `AgentFuncs` 列表逐个 `dlsym` 绑定到 `Agent` 的函数指针（缺失仅记 `Error` 跳过）。随后 `CollectApp::initAgent` 调用 `Agent::InitDrv(ISouthPlatform *pl)`，把 `CollectApp`（经 `SouthDataTransitLocal` 包装）作为南向平台接口传入插件。

```22:72:internal/app/collect/agent_plugin_so.cc
		int SoAgentPlugin::Load() {
			//已加载过
			so_file_ = plugin_path_ + "/" + cfg_->plugin;
			// ...
			handle_ = dlopen(so_file_.c_str(), RTLD_LAZY);
			// ...
		}
		// ...
		int SoAgentPlugin::CreateAgent(std::shared_ptr<Agent> &agent) {
			// ...
			for (auto func : AgentFuncs) {
				auto func_handle = dlsym(handle_, func.c_str());
				if (!func_handle) {
					Error("dlsym failed:{}, skip {}", dlerror(), func);
				}
				agent->SetFunc(func, func_handle);
			}
			return SUCCESS_X;
		}
```

```34:43:internal/app/collect/agent_impl.h
                static const std::vector<std::string> AgentFuncs = {
                    "InitDrv",          "FreeDrv",
                    "AddBoard",         "UpdateBoard",
                    "DeleteBoard",      "UpdateTemplate",
                    "GetConfigUI",      "GetValue",
                    "Control",          "StartBoardCollect",
                    "StopBoardCollect", "TestConnection",
                    "DebugConnection",  "AdvancedRPC",
                    "InitAddBoard",     "StartCollectAfterInit",
                    "GetMetrics"};
```

**要点**：`AgentManager` 是**插件内部**单例（`drivers/foundation`），用于把 `Board` 挂到 `IAgent` 并启动调度；**主程序不 dlopen 它**。主程序只通过上述 C 符号函数表与 `.so` 交互。

**`Match`**：不是 `.so` 导出符号，而是 `IAgent::Match` 虚函数，供 `AgentManager` 按 `transfer_param` 判断是否把新板卡并入已有 Agent（如 `UniverseAgent::Match` 比对 `ip/port/com`）。

### 3.2 驱动与编译产物映射表

| driver | 源码 | CMake `TARGET_NAME`（Linux 产物*） | 角色 |
|--------|------|-----------------------------------|------|
| modbus | `drivers/modbus/` | `modbus_driver` → `libmodbus_driver.so` | Modbus RTU/TCP/ASCII |
| iec104new | `drivers/iec104new/` | `iec104new_driver` | IEC 60870-5-104（lib60870） |
| iec61850 | `drivers/iec61850/` | `iec61850_driver` | IEC 61850 MMS 客户端采集 |
| snmp | `drivers/snmp/` | `snmp_driver` | SNMP v1/v2c/v3 |
| http | `drivers/http/` | `http_driver` | HTTP/REST 类采集 |
| virtual | `drivers/virtual/` | `virtual_driver` | 仿真随机测点 |
| universe | `drivers/universe/` | `universe_driver` | Lua/sol2 可编程流程 |
| iio | `drivers/iio/` | `iio_driver` | IIO（工业 IO） |
| lecs | `drivers/lecs/` | `lecs_driver` | LECS 专有帧 |
| santak | `drivers/santak/` | `santak_driver` | 山特等 UPS 专有协议 |
| localos | `drivers/localos/` | `localos_driver` | 本机 OS/资源（默认未参与构建） |
| iec104（旧） | `drivers/iec104/` | `iec104_driver` | 历史实现，默认不编 |
| assets | `drivers/assets/` | `asset_driver` | 资产类 |

\* Windows 上通常是 `<name>.dll`（无 `lib` 前缀）；`LIBRARY_OUTPUT_PATH = dist/plugins`（见 `drivers/CMakeLists.txt`）。

**顶层开关**：`drivers/CMakeLists.txt` 中 `# add_subdirectory(iec104)` 与 `# add_subdirectory(localos)` 被注释，**默认工程不编旧 `iec104` 与 `localos`**；`armv5` 上不编 `iec104new` 但仍编 `iec61850`。

### 3.3 Modbus 驱动详解

#### 3.3.1 继承关系

- **Agent**：`AbstractAgent` + `PingpongCommandExecutor`。
- **Command**：`ModbusCommand` → `ICommand`；持有 `ModbusRequestPacket` / `ModbusResponsePacket`。
- **Board**：基类 `Board`（foundation），命令由 `ModbusCommandBuilder` 构建。
- **Transfer**：不在 modbus 目录内定义，由 `SchedulerWorker` 按 `transfer_param` 创建（Modbus TCP 走 `TcpTransfer`）。

#### 3.3.2 帧结构与收发

分流：`ModbusRequestPacket` 构造时按 `protocol` 字符串选 `kModbusRTU` / `kModbusTCP` / `kModbusASCII` / `kModbusRTU_PDU`；TCP 无 CRC，RTU 用 `CheckManager::crc`，ASCII 用 `lrc`。

```4:18:drivers/modbus/protocol/modbus_packet.cpp
ModbusRequestPacket::ModbusRequestPacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : mode_(mode), addr_(addr), code_(code), regBegin_(regBegin), regNum_(regNum), protocol_(protocol) {
  if (protocol == "modbusRTU_PDU") {
    type_ = ModbusType::kModbusRTU_PDU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
  } else if (protocol == "modbusTCP") {
    type_ = ModbusType::kModbusTCP;
  } else if (protocol == "modbusASCII") {
    type_ = ModbusType::kModbusASCII;
    check_ = CheckManager::GetInstance().GetCheckFunc("lrc");
  } else {
    type_ = ModbusType::kModbusRTU;
    check_ = CheckManager::GetInstance().GetCheckFunc("crc");
  }
}
```

MBAP：TCP 读请求前 6 字节为事务/协议标识/长度，随后为单元标识与 PDU（见 `pack()` 中 `buf[0..5]` 与 `buf[6]`）。

**Modbus 异常帧未专门处理**：标准异常应答功能码为 `code | 0x80`，但当前 `unpack` 只比较 `buf[1]`/`buf[7]` 是否等于请求功能码，不一致就走"功能码不等"分支，**不会提取异常码 + 异常数据字节**（`drivers/modbus/protocol/modbus_packet.cpp:237-239, 282-284`）。

#### 3.3.3 寄存器合并与 concurrency 分片

- 手动命令：`ModbusCommand(manual_=true)`，在 `TryPushSpot` 中要求测点落在命令已声明窗口内。
- 自动命令：`Merge` 要求新区间与已有区间**相交或相邻**，合并后单包字节数受 `maxSize` 限制（RTU 252，TCP 放到约 65000）。

```392:418:drivers/modbus/protocol/modbus_packet.cpp
bool ModbusResponsePacket::Merge(uint regBegin, uint regEnd) {
  // ...
  int maxSize = 252;
  if (type_ == ModbusType::kModbusTCP) {
    maxSize = 65000;
  }
  int tRegBegin = std::min(regBegin, regBegin_);
  int tRegEnd = std::max(regBegin_ + regNum_ - 1, regEnd);
  int regSize = ((tRegEnd - tRegBegin + 1) * GetRegisterBitNum() + 7) / 8;
  if (regSize > maxSize) return false;
  regBegin_ = tRegBegin;
  regNum_ = tRegEnd - tRegBegin + 1;
  return true;
}
```

默认 concurrency 走 **`SchedulerWorker`**（foundation），与 iec104new 那种自建 reactor 不同。

### 3.4 IEC 104 / 104new 并存分析

- **构建层**：`drivers/CMakeLists.txt` 仅 `add_subdirectory(iec104new)`，`iec104` 被注释；当前主线只有 `iec104new_driver`；`drivers/iec104/` 保留完整源码与独立 CMakeLists（`iec104_driver`），**历史/备用**。
- **实现差异**：
  - **new**：基于 `lib60870`，`ConnectionManager` + `CS104_APCIParameters`、多连接冗余、`startCollect` 启独立 **`recover` / `workHandler` 线程**（`drivers/iec104new/protocol/104manager.cpp`）；`Iec104Agent` 继承 `AbstractAgent` 但 Board 由 `ConnectionManager` 驱动，不是 `PingpongCommandExecutor` 轮询。
  - **old**：`iec104_agent.h` 仍引 `scheduler_worker.h`，但 `iec104.cpp` 中 `InitDrv`/`AddBoard` 等**导出整体被注释**；自研协议栈 `iec104model.cpp`，与 new 的 lib60870 栈重复覆盖同一协议域。
- **结论**：主力 `iec104new`；旧 `iec104` 为技术债，**双栈并存、双份协议实现**。

### 3.5 IEC 61850 采集侧

- **与 north 并存**：`north/iec61850/` 是北向 `IedServer`；`drivers/iec61850/` 是南向采集，**共用 `third_party/libiec61850-1.5` 但职责不同**。
- **libiec61850 API**：
  - **报告订阅**：`IedConnection_getRCBValues`、`ClientReportControlBlock_*`、`IedConnection_installReportHandler`、`IedConnection_setRCBValues`。
  - **轮询读**：`IedConnection_readObject`。
- **模式**：**报告 + 轮询并存**：有 `readSpotMap` 时用 MMS 读；`reportMap` 走 RCB。

```42:48:drivers/iec61850/protocol/business/iec61850reader.cpp
    if (par->second->fc != IEC61850_FC_NONE) {
      read_result = IedConnection_readObject(temModel->conn->GetRunningConn(),
                                             &err, par->second->ref.c_str(), par->second->fc);
    } else {
      std::cout << "FC is empty!" << std::endl;
      continue;
    }
```

- **Board / Agent**：`IEC61850Board` / `IEC61850Agent`；内部自有 **`Threadscheduler`** 维护 `collectPool`/`blobPool`（与 `SchedulerWorker` **不同线程池**，多套并存）。

### 3.6 其他驱动概述

- **snmp**：`SnmpAgent` 继承 `AbstractAgent`，`snmp_pp`；支持 Trap。命令 `SnmpCommandBuilder`，执行 `SnmpCommandExecutor` / `Snmpv3CommandExecutor`。
- **http**：`HttpCommandExecutor` 用 cinatra/asio 发请求，响应体交给 `BinarySpotParser`。
- **universe**：`UniverseAgent` + `UniverseCommandExecutor`；`UniverseFlow::DO` 通过 **`RuntimeLua` + sol2** 跑脚本；`UniverseAgent::Match` 按 `com` 或 `ip/port` 比对。
- **virtual**：本地随机数生成测点，无网络。
- **iio**：读 IIO 设备文件/通道。
- **lecs / santak**：`AbstractAgent` + `PingpongCommandExecutor` + 专有帧。
- **localos**：自管 `AddBoard`/`DelBoard`；默认未参与构建。

### 3.7 驱动公共模式与反模式

**模式**：插件导出 C 符号 `InitDrv/...`；内部 `BoardManager::AddBoard<XXXCommandBuilder>` 建板 → `AgentManager::AddBoard<Agent, Executor>` 起采集 → `SpotValueManager` 回调 `ISouthPlatform::PushValue`。

**反模式**：多个驱动 **直接 `#include "agent_manager.cpp"` / `#include "board_manager.cpp"` 源文件**，同时又 `target_link_libraries(... drivers::foundation)`——**非常规构建方式**，易导致符号/重复定义，属技术债：

```7:14:drivers/modbus/modbus.cpp
#include "agent.h"
#include "agent_manager.cpp"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.cpp"
#include "board_manager.h"
```

### 3.8 已识别的设计问题

1. **硬编码安装路径 `/xbrother/...`**：`drivers/virtual/virtual_command_builder.cpp:78, 171-173`。
2. **`FreeDrv` 基本是空壳**：未释放线程/单例/回调（`drivers/modbus/modbus.cpp:36-39`，同类普遍）。
3. **iec104new 用 `std::cout`**：`drivers/iec104new/protocol/104manager.cpp:88-99`。
4. **IEC 61850 `Threadscheduler` 缩容用 `detach` 清理线程**：`drivers/iec61850/iec61850_thread_scheduler.cpp:65-72`。
5. **61850 采集侧 `std::cout` 调试输出**：`drivers/iec61850/protocol/business/iec61850reader.cpp:46, 164`；`iec61850.cpp:126`。
6. **Modbus 异常帧未按 `0x80+code` 解析**：`drivers/modbus/protocol/modbus_packet.cpp:237-239, 282-284`。
7. **RTU CRC/粘包已知问题**：`drivers/modbus/protocol/modbus_packet.cpp:250-251`。
8. **SNMP 执行路径打印 `std::cout`**：`drivers/snmp/snmpv3_command_executor.cpp:145`。
9. **iec104 / iec104new 双实现并存**：`drivers/CMakeLists.txt:41-42`。
10. **插件 API 使用 `std::string`/`BoardInfo`/`std::variant` 跨 `.so` 边界**：要求主程序与插件**完全同 ABI 同 `libstdc++` 编译**。见 `internal/app/collect/agent_impl.h:14-31` 和各 `MODBUS_EXPORT` 签名。
11. **多套线程模型并存**：`SchedulerWorker` / IEC 61850 `Threadscheduler` / iec104new `recover/workHandler` 各自独立。

### 3.9 插件 ABI / 卸载安全性

- **ABI**：重度依赖 `std::string`/`std::vector`/`std::variant`/`BoardInfo` 跨 so 边界，C++ ABI 非稳定；编译器/GLIBCXX 不匹配即崩。
- **`dlsym` 容错**：缺失符号仅 `Error` + `SetFunc(nullptr)`，后续调用可能 `NOT_EXIST_ERROR` 或隐藏空指针。
- **卸载**：`SoAgentPlugin::UnLoad` 仅 `dlclose`；`FreeDrv` 普遍**不清理** `SpotValueManager` 回调、`AgentManager::agents_`、iec104new/61850 自建线程、61850 detach 清理线程。**热卸载/反复加载不安全**，应在 `FreeDrv` 中 `StopAll` + 取消回调 + `join` 所有线程。

---

## 4. 北向通信层（north/*）

### 4.1 插件加载与结构

- **加载机制同 driver**：`SoNorthPlugin::Load` 调 `dlopen(..., RTLD_LAZY)`；`CreateNorth` 把 `Northor::NorthFuncs` 列出的符号 `dlsym` 绑到 `Northor`（`internal/app/north/north_plugin_so.cpp`）。
- **加载入口**：仅 `NorthorConf::path == "local"` 时生效（`remote` 被注释）；由 `NorthApp::initNorth` → `pluginMgr_->CreateNorth` 触发。

```28:30:internal/app/north/north_impl.h
		static const std::vector<std::string> NorthFuncs = {"InitNorth", "FreeNorth", "UpdateOption",
			"DeleteOption", "StartOption", "StopOption", "UpdateTemplateNorth", "GetConfigUINorth",
			"TestConnectionNorth", "DebugConnectionNorth", "AdvanceRPCNorth", "GetOptionStatus", "RefreshOption"};
```

- **构建条件**：`north/CMakeLists.txt` 里 armv5 或 `X_PRODUCT` 匹配 AU02 时才挂 `mqtt/iec61850/nats`，否则**只挂 `nats`**；`bnorth` 在根 CMake 中被注释，但 `north/bnorth/CMakeLists.txt` 仍定义 `CTCC/HNEP/ftp`（用于单独/其它顶层工程）。

### 4.2 DataTransit 路由机制

- **`NorthDataTransitLocal`** 实现 `INorthPlatform`，`Init` 里只保存单例 `north_` 指针（`NorthApp`），接口**全部原样回调** `north_`。即插件拿到的 `INorthPlatform*` = 中转包装 → 真实 `NorthApp`。
- **本地模式数据来源**：
  - 实时测点：`NorthApp::SubscribeValue/SubscribeEvent` 经 `IBroker* processApp_` 向 `process` 订阅队列。
  - 快照读：`collectApp_->PullValue`。
  - 历史：`tsdbApp_->GetHistoryData`。
  - 下行控制：`collectApp_->Control`。
  - 事件确认：`EventConfir` **是 TODO 空实现**（§4.6）。

```159:195:internal/app/north/north_app.cc
int NorthApp::SubscribeValue(std::shared_ptr<IQueue>& queue) {
  //队列名north.value.XX，其中XX为自增数字
  QueueConf conf = cfg_->subscribe.valueQueue;
  conf.queue = conf.queue + "." + std::to_string(++valueQueueCount_);

  //订阅上游处理器的测点队列
  int ret = processApp_->Subscribe(&conf, queue);
  ...
}

int NorthApp::SubscribeEvent(std::shared_ptr<IQueue>& queue) {
  QueueConf conf = cfg_->subscribe.eventQueue;
  conf.queue = conf.queue + "." + std::to_string(++eventQueueCount_);
  int ret = processApp_->Subscribe(&conf, queue);
  ...
}
```

- **远程模式（`GRPC` 编译开关）**：`NorthDataTransitRemote` 对 `SubscribeValue/Event` **直接返回并注释掉"北向直接订 MQ"**；`GetSnapValue`/`Control` 走 `NorthGrpcCli`。与 `SouthDataTransitRemote` 对称。但该分支存在半成品问题（§4.6）。

### 4.3 各北向插件详解

#### 4.3.1 MQTT
- **库**：Eclipse **mosquitto**（`mosquitto_new/connect_async/publish`，静态链接）。
- **Topic**：以设备 GUID 为 `SN`，`InitTopic` 拼出 `xlink/v1/<SN>/...`、`mrpc/request|response/<SN>/...` 等。
- **QoS**：`PushToServer` 虽然接收 `Qos` 参数，但 **`mosquitto_publish` 固定传 `0`（QoS 0），`retain` 固定 `false`**——**接口 QoS 参数从未生效**（`north/mqtt/mqtt_client.cpp:1435-1441`）。
- **下行**：`OnMessage` 通过 `mosquitto_message_callback_set`；`MqttCenter::Control` 透传 `m_pl->Control`。
- **Web 旁路**：`MqttCenter::InitShm` 打开名为 `xweb-xnorth` 的共享内存，并按端口 **101** 监听。
- **断点续传**：`UpdateOption` 支持 `breakpoint`/`breakCache` 走 TF 卡/本地目录；历史补发走 `m_topicPubHistory`；失败时 `PushToServer` 有 `failDelay` 倍增等待。

#### 4.3.2 NATS
- **库**：NATS C 客户端。
- **与进程内总线的关系**：采集→process→北向主路径是 `ProcessApp` 的队列+线程池**而非** NATS；`nats_northor` 插件只是把进程内已订阅的 `IQueue` 再 `natsConnection_Publish` 到外部 NATS。
- **Subject**：**写死 `"xboard"`**（`north/nats/nats_client.cpp:18-23`），多租户隔离弱。
- **连接策略**：`SetMaxReconnect(-1)` 无限重连；`SetRetryOnFailedConnect`=true。
- **未见 NATS queue-group / queue-subscriber 模式**。
- **未订阅 event**：`NatsCenter::InitNorth` 只 `SubscribeValue`（对比 MQTT 还 `InitSubEvent`）。

#### 4.3.3 IEC 61850 Server
- **形态**：基于 libiec61850 的 `IedServer`（MMS）：`IedServer_create`、`IedServer_setControlHandler`、`IedServer_handleWriteAccess`、文件服务 `IedServer_setFilestoreBasepath` + `MmsServer_installFileAccessHandler`。
- **建模**：`ConfigFileParser_createModelFromConfigFileEx` 从配置建 `IedModel`；`IEC61850ResourceManager` 解析 Excel 资源映射。
- **GOOSE/SV**：**未检索到相关符号**——当前实现偏 MMS Server + 遥控/文件。

#### 4.3.4 SNMP Agent
- **栈**：SNMP++/UDP，`SnmpService::StartServer` `SOCK_DGRAM` bind 端口。
- **MIB**：`MibManager` 维护 RID↔OID 映射 + 页面自定义 OID 规则。
- **Trap**：**未检出 Trap 发送/Inform** 实现，当前是 Get/GetNext/Set 响应型。
- **下行控制**：`ControlCallFunc` 调 `pl->Control(spot_id, value)`。

#### 4.3.5 bnorth（CTCC / HNEP / FTP）
- **CTCC / HNEP**：`CTCC_message.h`、`HNEP_message.h` 定义 TSemaphore、告警、时间块等报文结构，配合 xpack XML/JSON 序列化；`*_center.cpp` 组装存储、SOAP 服务、规则调度、告警管理、客户端中心（典型运营商 B 接口：**SOAP/WebService + SQLite + 规则派发**）。
- **FTP**：`BFtpService` 用 fineftp 开 FTP 服务；`SCHEMECONFIG`/`TODAYHISDATA` 等目录与 `cp` 系统命令交换标准配置、历史文件。`b_ftp_service.cpp` JSON 配置中包含 `sc/sc123` 演示默认账号密码。

### 4.4 上行数据分类

| 类别 | 典型路径 |
|------|----------|
| 实时遥测/遥信 | collect → `ProcessApp::Publish` → 各订阅者队列 → MQTT/NATS `RecvSpotValue` → 对外 `Publish`；或 IEC61850/SNMP 在各自线程从 `INorthPlatform`/MIB 更新 |
| 事件/告警 | MQTT `InitSubEvent` + `m_topicPubEvent`；运营商 `failed_alarm_recorder.cpp` 有限重试；`EventConfir` 未实现（§4.6） |
| 批量/历史补发 | MQTT `m_topicPubHistory`、`LoadBreakCache`/断点目录、`PushHistoryValue`；tsdb 侧 `GetHistoryValue` |
| 文件型 | `NorthApp::Open/Write/Close` 对 MQTT/NATS 的 `AdvanceRPCNorth` 走 blob 通道；bnorth FTP 上传历史/配置 |

### 4.5 collect ↔ north 数据载体

- **local（单进程）**：
  - 上行实时：**内存队列 + process 线程池**（`ProcessApp::Publish` → `IQueue::Push`），**非** gRPC/NATS。
  - 快照/控制：`NorthApp` 对 `CollectApp` **直接 C++ 虚调用**。
  - 历史：`NorthApp` → `tsdb` **直接 C++ 调用**。
- **remote（GRPC）**：使用 gRPC 客户端（`NorthGrpcCli`）访问对端；**与 NATS/MQTT 无关**（NATS 仅作对外北向通道）。

### 4.6 已识别的设计问题

1. **`NorthDataTransitRemote` 订阅为空壳 + 重复定义**：`internal/app/north/north_datatransit_impl.cpp:81-91` 左右，`#ifdef GRPC` 块内又出现**第二次 `NorthDataTransitLocal::SubscribeEvent/UnSubscribeEvent`**，语义与声明不一致。
2. **`NorthDataTransitRemote` 无法实例化**（若启用 GRPC）：头文件没声明 `BlobPusherCreate/Destory/AdvanceRPCSouth/AdvanceRPCNorth` 等 `INorthPlatform` 纯虚函数的 override（对照 `internal/pkg/platform/platform.h:12-69` 的接口），**C++ 规则下抽象类不可实例化**。说明**当前工程实际未开 GRPC**，开则编不过。
3. **事件确认未实现**：`internal/app/north/north_app.cc:344-347` `EventConfir` 含 `// TODO`。
4. **`BlobPusherDestory` 赋值误写**：`if (*iter = bp)`（`internal/app/north/north_app.cc:361` 附近），应是 `==`。
5. **MQTT 声称 QoS 参数但恒为 0**：`north/mqtt/mqtt_client.cpp:1435-1441`。
6. **`ProcessApp::processFunc` 全局锁**：`internal/app/process/process_app.cc:318-330` 对 `pushLock_` 全局限流，多北向/多队列并发时被**串行化**。
7. **NATS subject 写死 `"xboard"`**：`north/nats/nats_client.cpp:18-23`。
8. **SNMP 硬编码默认配置路径**：`north/snmp/snmp_center.cpp:33-39`；`b_ftp_service.cpp:114-120` 含默认明文账号（模板但仍属风险）。

### 4.7 DTO 与扩展性建议

- **统一上行 DTO**：在 `process` 出口或 `INorthPlatform` 之下收敛为版本化 schema（如 `NorthEnvelope.proto`），各北向只做 DTO→协议编码，避免每加一个北向就重写一遍转换。
- **QoS 与背压**：MQTT 真实启用 QoS1/2，或分离"告警"与"遥测"的队列/策略。
- **持久化重传**：平台层实现带磁盘队列的 at-least-once，不要在运营商 `FailedAlarmRecorder`、MQTT 断点目录等散点修补。
- **清理 Remote DataTransit**：要么补齐要么删除，避免"半套 RPC + 半套订 MQ"的双轨泥潭。

---

## 5. 应用层与进程治理

### 5.1 AppManager 与 AppPlugin

**生命周期**（`internal/appmgr/app_manager.cc`）：

- `Init`：创建 `AppPluginManager` → 读 `apps.json` → 对 `deps`（逗号分隔）做拓扑排序 → 对已启用 app 按拓扑顺序 `CreateApp` → `Init` → 记入 `appList_`/`appMap_`。
- `Start`：按 `appList_` **正序** `IApp::Start`；主线程 `cv_.wait` 直到 `Stop`。
- `Stop`：**逆序** `IApp::Stop`，再唤醒主循环。

**接口**：

- `IApp`：`Init(IAppContext*) / Start / Stop / GetName / GetVersion`（`internal/app/app.h`）。
- `SoAppPlugin::CreateApp` → `dlsym(handle_, "CreateApp")` 返回 `IApp*`；各 app `.so` 导出 `IApp* CreateApp()`。
- `IAppPlugin`：`Load / UnLoad / CreateApp / GetVersion`。

**动态 vs 静态**：

- `AppConf.path == "local"` 时用 `SoAppPlugin` → `dlopen` 加载 `libXXX_app.so`；`remote`（`RpcAppPlugin`）在 `app_plugin_manager.cpp:92-99` 被注释。
- 主程序 `cmd/xboard/main.cpp` 静态链接 `appmgr`，业务 app 以 CMake `MODULE` 共享库存在。

**`IAppContext`**（`internal/appcontext.h` 仅空基类）：各 app 拿到后都要 `dynamic_cast<AppManager*>` 去取兄弟 app。**抽象泄漏**。

### 5.2 单进程 vs 多进程部署模型

**没有显式模式开关**，运行形态由：① 部署启动几个进程；② 每个进程的 `apps.json` 里 `enable/deps` 共同决定。

**关键发现**：

- `cmd/xboard/main.cpp` 用 `EnvVar::CombineConf + env.json`；
- `cmd/api/main.cpp`、`cmd/collect/main.cpp`、`cmd/strategy/main.cpp` 等**直接 `xpack::json::decode_file`、不读 env.json**，与主进程不一致；
- **`cmd/CMakeLists.txt` 仅 `add_executable(xboard.v2)`**，上述子 `main.cpp` **不会被编进当前 CMake 工程**。

**启动依赖**：`apps.json` 的 `deps` + `AppManager::topoSort`（无环保证），多进程无全局协调器，需各进程配置一致。

**IPC 一览**：

- **同进程**：`AppManager::GetAppByName` + `dynamic_cast` + 直接调用（`api_app.cc:2946-2984`）。
- **gRPC**：`GrpcApp` 聚合 `Collect/North/Strategy/Tsdb` 服务，但内部仍 `getCollectApp()` 等**本进程转调**（`grpc_app.cpp:90+`）。
- **NATS**：仅北向协议，**非** app 间总线。
- **共享内存**：`north/util/xshm.cc`、`pkg/shared_resource/shr_center.*`；策略 `StrategySpotCache` 会 `Attach`（`strategy_schedule_simple.cpp:46`）。
- **命名管道**：`syswatch` 与子进程交互。

```mermaid
flowchart LR
  subgraph single["单进程 xboard.v2"]
    AM[AppManager]
    P[process] --> C[collect]
    N[north]
    S[strategy]
    T[tsdb]
    E[event] --> T
    A[api]
    G[grpc]
    A -->|GetAppByName| C
    A --> N
    G -->|方法转调| C
  end
```

### 5.3 API App

- **HTTP 栈**：**handy**（`handy::HttpServer` / `MultiBase`）**不是 cinatra**；`api_app.h` 里 cinatra 是注释/未用路径。
- **路由**：扁平路径，如 `/value`、`/strategy/list`、`/event/eventInfo`；北向相关是 **`/api/v2/configs/xbroker/xnorth...`**（`api_app.cc:201-211`），**没有 `/api/v3/` 前缀**——与早期旧文档矛盾。
- **与其它 app 交互**：`appmgr->GetAppByName("collect"|"north"|...)` 后 `dynamic_cast` 调 protobuf 风格 API。

### 5.4 Event App

- **事件源**：从 `process`（IBroker）订阅测点队列（`event_app.cc:65-96`），处理器链 `change / threshold / status / soe / lose / compress / filter`；与 `CollectApp` 直连取 Board 信息（`event_app.cc:77-87`）。
- **存储**：主路径是 **SQLite**（`EventOptionDBSqlite`、`RuleOptionDBSqlite`）；**不是** LevelDB。
- **下游**：`OutputDB` 落库；`OutputMQ` 通过 `IBroker::PushEvent` 把事件推回 process 的 topic（`output_mq.cc:39-41`），供其它订阅方消费。

### 5.5 Strategy App

- **当前实现是 C02 条件解释器**（`strategy_interprete_C02.cpp`：时间/测点比较与逻辑组合），**`internal/app/strategy` 中未找到 sol2/Lua 使用**。
- `cmake/lua5.cmake`、`sol2.cmake` **更可能是给采集驱动用的**（`collect_app.cc` 有 `lua_extra_library` 配置），不是 strategy 规则引擎。
- **调度**：`StrategyScheduleSimple`：数据触发线程 + 时间触发线程（cron 式）；`eventTrigger` 线程代码**被注释**（`strategy_schedule_simple.cpp:76-79`）。
- **"规则"**：策略侧 protobuf `strategy.proto` + 条件 + 动作；事件侧 SQLite 规则表；**二者概念重叠但物理分离**，产品边界需文档化。

### 5.6 TSDB App（三套存储"徒有其名"）

**真相**（与早期文档宣传的"LevelDB / SQLite / MDBX 三选一"不符）：

- **时序数据引擎** `TsdbEngineHelper`：仅 `leveldb` 与 `file` 两种实现（`internal/app/tsdb/tsdb_engine_helper.cpp:12-24`）。
- **配置/元数据库** `TsdbConfDBHelper`：仅 `sqlite` 分支启用，`mdbx` 分支**被注释**（`tsdb_conf_db_helper.cpp:12-24`）。
- **MDBX** 在 `tsdb_conf_db_mdbx.*`、`north_option_db_mdbx.*` 中存在但**未接好**。

即：
- **LevelDB**：时序主存储（可挂 TF 卡或本地目录）。
- **SQLite**：TSDB 配置/元数据 + event/rule。
- **MDBX**：偏可选/北向配置方向，**未形成运行时并列引擎**。

**写入**：`TsdbApp` 从 process 订阅测点队列 → `TsdbEngineHelper` 写入；event 与 tsdb 通过 `SetEventStorage` 联动（`tsdb_app.cc:136-142`）。

**查询**：HTTP `/offline_sync`、`/xtsdb/get`、`/xtsdb/set`（`api_app.cc:223-225`）；gRPC `Tsdb::Service`（若启用）。

### 5.7 进程守护生态（四个"watchdog"的职责边界）

| 组件 | 路径 | 职责 |
|------|------|------|
| **`internal/app/watchdog`** | `internal/app/watchdog/` | **并不是**独立 watchdog 服务。主要是 I2C `eeprom` + `auth.cpp`（实为 `CollectApp::checkAuth`）。**不在 `configs/apps.json` 的 app 列表**。 |
| **`syswatch`** | `syswatch/` | **多进程监管**：INI 配置、`process::launch` 启子进程、`SIGCHLD`、`loopWaitAll` 周期检查、心跳/恢复。 |
| **`xwatchdog`** | `xwatchdog/xwatchdog.cpp` | **内核硬件看门狗**：打开 `/dev/watchdog`、`ioctl` 设超时、喂狗。 |
| **`xmonit`** | `xmonit/xmonit.cpp` | **监控 syswatch 进程存活**：不存在则执行安装脚本重启。 |

**设计问题**：四个名字相近但职责完全不同，命名混乱，缺少统一的"进程治理"文档；`internal/app/watchdog` 命名**误导严重**。

### 5.8 配置管理与热更新

- `XBoardConf` = `logger` + `app_manager`（`apps`、`plugin_path`）。
- `EnvVar::CombineConf`（`internal/pkg/env/env.h:35-49`）：若配置文件不存在或为空，**用内嵌默认 JSON 解码并写回**；否则读文件 + `envCfg->ReplaceString` 替换占位符（`@RUNPATH@` 等）。
- **无 inotify、无定时热更新**：一次性加载。改 `apps.json` 需重启进程才会重新 `dlopen`。
- **非原子写**：普通 `ofstream`，崩溃可能留半文件。

### 5.9 IPC 一览（补充 §5.2）

- **gRPC**：`GrpcApp` 聚合多服务但实为本进程转调；跨进程能力需部署者自己起 client。
- **NATS**：仅北向协议，**非** 跨 app 总线。
- **共享内存**：`north/util/xshm.cc`、`SHRCenter` 资源同步、策略 `StrategySpotCache::Attach`。
- **进程内主路径**：`IBroker` 队列 + `PUSHDIRECT` 与 protobuf 结构（`internal/pkg/broker/broker.h`）。

### 5.10 构建系统（CMake 模块与产物）

- 根 `CMakeLists.txt`：`internal / cmd / drivers / north / syswatch / xwatchdog / xmonit`；`# add_subdirectory(test)` 注释。
- `internal/app/CMakeLists.txt`：仅 `collect/north/process/strategy/tsdb/api/event`，**未** `add_subdirectory(grpc)`，而 `internal/app/grpc/` **无 CMakeLists**——grpc app **很可能未纳入当前 CMake 构建图**。
- `cmake/` 模块：`handy / protobuf / leveldb / nats / sol2 / cinatra` 等。
- `cmd/CMakeLists.txt` 只构建 `xboard.v2`；其它 `cmd/*/main.cpp` 如需单独可执行，需要**外部 `KE_BUILD`** 体系。
- `KE_BUILD / KE_BUILD_XPK`：`.cursorignore` 屏蔽，无法展开——外部打包体系。

### 5.11 已识别的设计问题

1. **`IAppContext` 空壳**：所有 app 靠 `dynamic_cast<AppManager*>` 取兄弟 app，抽象泄漏（`internal/appcontext.h:1-8`）。
2. **远程插件 `RpcAppPlugin` 仅注释**：`internal/appmgr/app_plugin_manager.cpp:92-99`。
3. **多进程/单进程无显式字段**：仅靠 `apps.json` + 部署方式，运维易混。
4. **主 main 与子 main 配置加载不一致**：`cmd/xboard` 用 `EnvVar` 组合，`cmd/collect` 等直读，行为不一致。
5. **TSDB "三引擎"名实不符**：见 §5.6。
6. **grpc app 未接入 CMake**：`internal/app/grpc` 无 CMakeLists，与 `grpc_app.h` 存在矛盾。
7. **Watchdog 命名混乱**：§5.7。
8. **`CombineConf` 非原子写、无热更新**：`internal/pkg/env/env.h:35-49`。
9. **Strategy 与 Event 规则域重叠**（§5.5）。
10. **API 版本前缀不一致**：实际是 `/api/v2/...`（`api_app.cc:201-211`），若文档/前端写 v3 需反向代理改写。
11. **示例配置不一致**：`cmd/strategy/xboard.json` 结构**不符合** `XBoardConf`（`internal/pkg/config/xboardconf.h`）。
12. **`cmd/xboard/xboard.json` 缺 `app_manager`**（对比 `configs/xboard.json`），与 `XBoardConf` 期望不一致。
13. **依赖图未显式文档化**：`apps.json` 是唯一真相源，缺高层依赖图文档。
14. **NATS + gRPC 双栈**：`north_app.cc` 的 NATS 与 `grpc_app` 并存，跨进程场景下何时用哪个需规范。

---

## 6. 共享基础设施（pkg/ + internal/pkg 横切）

### 6.1 核心领域模型（Board / Spot / Command / Transfer）

**Board / 设备配置（schema）**：
- **静态板卡配置**：`pkg/boarddef/board_info.h` 的 `BoardInfo`、`BoardStatus`、`InterruptRule`；`transfer_param`、`protocol_param` 等为**分号键值字符串**，与 `ITransfer` 工厂参数风格一致。
- **CMDB 设备条目**：`pkg/cmdbapi/resource.h` 的 `BoardItem`/`BoardItems`（XPACK JSON 映射），及兼容 KE 的 `BoardItem4KE`。
- **运行时板卡对象**：`drivers/foundation/src/board.h` 的 `Board` 持 `shared_ptr<BoardInfo>`，通过 include `board_info.h` 引用。

**关键结论：`BoardInfo` / `SpotValue` 单份定义在 `pkg/boarddef`**，foundation 只是 include 使用，**没有同名双份**。`Spot` / `Command` / `Board` 类仅在 foundation，pkg 侧无重复。

**Spot / 测点值**：
- 跨模块值：`pkg/boarddef/spot_value.h` 的 `SpotValue`、`XbrotherStatus`、`XbrotherSpotType`、`OrderMetric`/`BoardMetric`。
- 采集运行时 `Spot`（`drivers/foundation/src/spot.h`）含 `std::variant` 缓存值，与 `SpotValue` 不同名、不同职责。

**Command**：`drivers/foundation/src/command.h` 的 `ICommand`/`Command`/`CommandStatus` 位域；**不在 `pkg/boarddef` 重复**。

**驱动 C ABI**：`pkg/boarddef/agent.h` 声明 `AddBoard/GetValue/Control` 等，`Control` 的值参数是 `std::variant<int64_t,double,std::string>`（`agent.h:58-59`）。

**Transfer**：`BoardInfo::transfer_param`（字符串）→ `CreateTransfer` 解析（`pkg/iotransfer/base/transfer.cc`）；接口在 `pkg/iotransfer/base/transfer.h`。

**版本演化**：`pkg/iotransfer/base/version.h` 有 `kTransferVersion = "1.0.0"`；**`BoardInfo` 无独立 schema 版本号**，演化靠字段与 CMDB JSON / Excel 列约定——弱隐式契约。

### 6.2 iotransfer 抽象与各实现

**抽象接口** `ITransfer`（`pkg/iotransfer/base/transfer.h`）：`Flush / Connect / Close / Send / Recv（两版）/ Reset / IsConnected`；默认 `SendWithParam / RecvWithParam` 返回 -1。

**`CreateTransfer` 支持的实现**（`pkg/iotransfer/base/transfer.cc`）：`TcpTransfer`、`TcpServerTransfer`、`ComTransfer`、`UdpTransfer`、`UdpServerTransfer`、`UdpCommonServerTransfer`、`VirtualTransfer`（缺省）。**仓库 `pkg/iotransfer` 内无 shm Transfer、无 Modbus 专用 Transfer**（Modbus 用通用 TCP/串口）。

**Recv / 超时 / 唤醒约定**：

- TCP：`Send(..., len==0)` 向 **eventfd** 写入打断 `poll`（`tcp_transfer.cc:376-388`）；`Recv(buf==nullptr)` 仅对 eventfd 做一段 `poll`（耗超时）（`tcp_transfer.cc:484-499`）。UDP 同类（`udp_transfer.cc:124-139`）。
- **串口** `ComTransfer::Send(len==0)` 直接返回 0，**无 eventfd**（`com_transfer.cpp:49-52`）——**与 TCP/UDP 语义不一致**。

**连接池 / 重连 / keepalive**：

- TCP 客户端：`isConnectd()` 失败自动 `Connect()`；`Send` 失败 `Close() + sleep(timeout_)`（`tcp_transfer.cc:391-424`）。有 `SO_KEEPALIVE` + `TCP_KEEPIDLE/INTVL/CNT`（297-326 行）。支持**双 IP**（addr 中逗号分隔），`Close()` 切换 socket。
- TCP 服务端：`handy::TcpServer` + 按客户端 IP 维护连接/消息队列（`tcp_server_transfer.cc:58-120`）。
- 串口：`WzSerialPort::reconnection()`。

**异步**：接口全部同步阻塞 + `poll`/非阻塞 socket；**无**协程/async 抽象。

### 6.3 CMDB 配置对象模型

- **本地 JSON**：`Cmjson` 实现 `IResource`，`xpack::json::decode_file` 读单文件 `path_`（`cmjson.cc:43-70`）；与 `configs/resources.json` 结构（`BoardItems::boards`）一致。
- **远端 gRPC**：`CMGrpc`（`cm_grpc.h`）同实现 `IResource`；`pkg/cmdbapi/xcmdb.proto` 定义 `Cmdb` 服务。
- **HTTP**：`cm_http.h` / `cm_http_ke.h`（KE 变体）。
- **全量 HTTP 拉取**：`SHRCenter::UpdateResource` 用 cinatra `get` 固定 URL（`shr_center.cpp:27-57`）——**另一条路径**，非 `IResource`。

**配置映射**：`resource.h` 用 xpack；`cmjson` 直接 decode 整个文件到 `BoardItems`（**热路径重复 parse 风险**，见 §6.9）。

### 6.4 shared_resource 订阅/发布

- **观察者**：`IResourceSubscriber` 三个纯虚回调（`IResource_subscriber.h`）；`SHRCenter` 维护 `weak_ptr` 列表（`shr_center.h:66-68`）。
- **事件队列**：`SHREvent` + `CBlockQueue` 后台线程 `ProcessSHREvent`（`shr_center.cpp:84-108`）。
- **粒度**：注释写明**未按资源细分**，**全部订阅者**都收到同类事件（`shr_center.cpp:60`）——订阅粒度过粗。

### 6.5 template 模板解析（Excel / JSON）

- **主路径**：`LoadManager::LoadFromExcel`（`pkg/template/load_template.cpp`）用 **OpenXLSX** `XLDocument::open`，按 sheet 名（`label.h`）读"设备信息 / 读测点 / 写测点 / 命令 / SOE"到 `BoardTemplate`。
- **JSON schema**：`configs/xtemplate/schema*.json`，与 `LoadManager` 无直接代码耦合。
- **备用**：另有 `pkg/util/encoding/excel/excel_reader.*`（**tinyxml2 + zip** 自解析 xlsx），**与 OpenXLSX 路径并存**。
- **DB 路径**：`LoadFromDb` 当前为**空实现**（`load_template.cpp:257`）。

### 6.6 util 与 timer

- `pkg/util/timer/timer.{h,cc}`：`CTimerManager` 多级**时间轮**（`WHEEL_NUM` 5，`GRANULARITY` 1ms），`DetectTimerList` + `AddTimer`/`RemoveTimer`。
- **使用者**：`internal/app/event/event_app.cc:126` 创建 `std::make_shared<CTimerManager>()`；`CThreadTimer` 仅前向声明，**无实现**。
- 其它：日志 `pkg/util/log/`；字符串 `x_split / x_replace`；文件、时间、HTTP 客户端、加密、tar(microtar)、`c_block_queue.h`、`msg_manager.h`——**"what"式工具杂烩**，缺统一边界。

### 6.7 error 错误码体系

- 宏定义：`pkg/error/error_code.h`，分段（公共、agent、transfer 300–399、parser、resource、queue、mdbx、north、strategy 等）。
- 字符串表：`pkg/error/error_code.cpp` 的 `kErrorMessage` + `getErrMsg`。
- 跨 so：**int + 头文件宏**，**无 ABI 稳定层**。
- **与 `CommandStatus` 两套语义并行**（§6.9），跨层重复。

### 6.8 测试现状

- 入口：`test/CMakeLists.txt` 仅 `add_subdirectory(north)`，**gtest 整体被注释**。
- 用例（6 个 cpp）：`north/snmp`、`north/foundation`、`northor`、`mqtttest`、`driver`、`common/device_script`。
- 已损坏：`foundation_test.cpp:6` 引用的 `shared_resource/shared_resource_manager.h` 仓库中**不存在**。
- 未挂入：`pkg/util/crypto/decrypt_test.cpp`（独立 gtest 风格）。
- **完全缺失**：`iotransfer`、`cmdbapi`、`shared_resource`、`template`、`timer` 的单测。
- **总体偏集成/手工/不完整**；顶层 CMake 也 `# add_subdirectory(test)` 注释掉了（§7）。

### 6.9 已识别的设计问题

1. **订阅者遍历时 `erase` + `it++` 混用（潜在 UB）**：`pkg/shared_resource/shr_center.cpp:115-124, 131-139, 147-155`。
2. **`Cmjson` 每次全文件解码**：`pkg/cmdbapi/cmjson.cc:45-46, 65-66`——热路径重复 parse。
3. **`SHRCenter::UpdateResource` 大 JSON 一次性进内存**：`shr_center.cpp:46-47`。
4. **Excel `OpenXLSX` 整文件打开 + 逐行扫**：`pkg/template/load_template.cpp:59-62, 100-112` ——大表启动耗时。
5. **`catch (const std::exception ex)` 按值切片**：`load_template.cpp:251`。
6. **`VirtualTransfer::Send` 未处理 `len==0`**：与 TCP/UDP 语义不一致（`virtual_transfer.cc:13-18`）。
7. **`ComTransfer::Send(len==0)` 无 eventfd 唤醒**：与 TCP/UDP 不一致（`com_transfer.cpp:49-52`）。
8. **`ITransfer` 注释与实现返回值矛盾**：注释说 Recv 返回 0 成功，TCP 实际返回已读字节数（`tcp_transfer.cc:448-481`）。
9. **`SHRCenter` 全局单例 + 多把锁 + 订阅粒度不分资源**：`shr_center.h:37-39`、`shr_center.cpp:60`。
10. **错误码宏（`pkg/error`）与 `CommandStatus`（foundation）两套并行**：`error_code.h` vs `command.h:15-30`——跨层映射负担。
11. **`Board`/`Spot` 热路径 `std::variant`**：`board.h:28, 69, 95`、`spot.h:24` ——常规"variant 代价"审查项。
12. **`foundation_test` 依赖缺失头文件**：`test/north/foundation/foundation_test.cpp:6`。
13. **`ITransfer` 无异步接口**：需求异步/协程时上层必须自己包线程。

---

## 7. 部署、第三方与全局反模式

### 7.1 可执行产物与启动拓扑

**顶层 CMake 实际产生的可执行**：

```1:17:CMakeLists.txt
cmake_minimum_required(VERSION 3.16)

project(xboard)

SET(CMAKE_CXX_FLAGS_DEBUG "$ENV{CXXFLAGS} -O0 -Wall -ggdb3")
SET(CMAKE_CXX_FLAGS_RELEASE "$ENV{CXXFLAGS} -s -O3 -Wall")

add_subdirectory(internal)
add_subdirectory(cmd)
add_subdirectory(drivers)
add_subdirectory(north)
add_subdirectory(syswatch)
add_subdirectory(xwatchdog)
add_subdirectory(xmonit)
# add_subdirectory(test)
```

| 可执行名 | 定义位置 | 输出路径 |
|---------|---------|----------|
| `xboard.v2` | `cmd/CMakeLists.txt` → `TARGET_NAME xboard.v2`，仅链 `cmd/xboard/main.cpp` | `cmd/../dist/bin` |
| `syswatch` | `syswatch/CMakeLists.txt` | 默认构建树 |
| `xwatchdog` | `xwatchdog/CMakeLists.txt` | 默认构建树 |
| `Xmonit` | `xmonit/CMakeLists.txt` | 默认构建树 |

**主进程 `xboard.v2` 的 main**：

```21:99:cmd/xboard/main.cpp
int main(int argc, char *argv[]) {
  //命令行参数，支持配置文件和版本号
  cmdline::parser p;
  p.add<std::string>("cfg", 'f', "config file path", false, "xboard.json");
  p.add<std::string>("env", 'e', "env file path", false, "env.json");
  p.add("version", 'v', "show version");
  p.add("gitinfo", 'g', "show gitinfo");
  p.parse_check(argc, argv);
  // ...
  xbrother::EnvVar::GetInstance()->Init(p.get<std::string>("env"));
  std::shared_ptr<xbrother::XBoardConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<xbrother::XBoardConf>(p.get<std::string>("cfg"), xboard_json, cfg);
  // ...
  kAppMgr = std::make_shared<xbrother::xboard::AppManager>();
  int ret = kAppMgr->Init(cfg);
  // ...
  ret = kAppMgr->Start();
  // ...
  sleep(5);
  return 0;
}
```

**关键发现（与早期文档矛盾）**：
- `cmd/api`、`cmd/collect`、`cmd/north`、`cmd/strategy`、`cmd/tsdb` 下均有 `main.cpp`（`cmdline + xpack + AppManager`），但 **`cmd/CMakeLists.txt` 仅 `add_executable` 一个 `xboard.v2`**——这些 `main` **在当前工程中不会被编译成独立可执行**，更像历史或 `KE_BUILD` 使用的备用入口。早期 `xboard-architecture.md` 中画的"多进程部署"可执行布局需要由 `KE_BUILD` 外部体系补齐才能成立。
- 运维启动：`init/xboardConsole` 调用 `${MAINPATH}/bin/xboard.v2 -f .../xboard.json -e .../env.json`，设 `LD_LIBRARY_PATH` + `STXXLCFG`。

**动态库产物**：
- `internal/appmgr` → `dist/libs`；各 app 目标名 `collect_app`、`north_app`... 生成 `lib*_app.so`（与 `configs/apps.json` 对应）。
- `drivers/CMakeLists.txt` `LIBRARY_OUTPUT_PATH = ../dist/plugins`；各驱动 `MODULE`（`libmodbus_driver.so` 等）。
- `north/CMakeLists.txt` 按架构/`X_PRODUCT` 条件编译各北向插件。

### 7.2 配置文件 ↔ 应用 对应表

```1:17:configs/xboard.json
{
    "logger": { ... },
    "app_manager": {
        "apps": "@RUNPATH@/config/apps.json",
        "plugin_path": "@RUNPATH@/libs"
    }
}
```

| 配置 JSON | 用途 |
|-----------|------|
| `xboard.json` | 主进程 `xboard.v2` / AppManager 总控 |
| `apps.json` | 启用哪些 `lib*_app.so` 及 `deps` DAG |
| `env.json` | `-e` 参数，与 `xboard.json` 组合 |
| `collect.json` | 采集 app；内含 `agent_manager.agents`、`resource.path` 等 |
| `agents.json` | 驱动插件清单（如 `libmodbus_driver.so`） |
| `resources.json` | 设备/board 资源列表（`Cmjson` 读） |
| `north.json` / `norths.json` | 北向 |
| `tsdb.json` / `leveldb.json` / `sqlite.json` / `mdbx.json` | 存储相关 |
| `strategy.json` / `api.json` / `grpc.json` / `processors.json` / `event.json` | 对应 app |
| `configs/xtemplate/*` | 协议模板（schema*.json、UI、脚本）；`collect.json` 中示例路径指向 `/xbrother/app/xtemplate/...` |

### 7.3 第三方依赖清单

仓库策略是 **"`third_party/` 内嵌源码"**，无 conan/vcpkg，根目录也**无顶层 LICENSE**。

| 名称 | 版本/线索 | 用途 | 是否内嵌 | 治理建议 |
|------|----------|------|---------|---------|
| gRPC | `third_party/grpc`（含 protobuf、boringssl 等全树） | RPC；`internal/app/grpc/*`（未挂 CMake） | 内嵌 | 高优：系统包或子模块化 |
| protobuf | `cmake/protobuf.cmake` 指向 grpc 内 | proto 生成 | 内嵌 | 与 gRPC 绑 |
| asio | `asio-1.18.2` | 网络 | 内嵌 | 可升，与 cinatra/handy 重叠 |
| cinatra | `cinatra-0.1.0` | HTTP | 内嵌 | 与 handy 重叠 |
| spdlog | `cmake/spdlog.cmake` | 日志 | 内嵌 | 常规升级 |
| nlohmann-json | `nlohmann_json-3.9.1` | JSON | 内嵌 | 与 rapidjson/xpack 重复 |
| rapidjson | `rapidjson-1.1.0` | JSON | 内嵌 | 可统一 |
| xpack | `xpack-1.0.2` + `xpack/` | 序列化反射（备用 `main` 用） | 内嵌 | 与 nlohmann 重叠 |
| LevelDB | `leveldb/` | TSDB 主存储 | 内嵌 | 可评估 RocksDB |
| SQLite | `sqlite/` | 多 app | 内嵌 | 常规 |
| libmdbx | `libmdbx/` | 备用存储 | 内嵌 | API 兼容评估 |
| STXXL | `stxxl/` | 外存容器；`STXXLCFG` 环境变量 | 内嵌 | 小众，维护成本高 |
| libiec61850 | `libiec61850-1.5/` | 61850 驱动与北向共享 | 内嵌 | CVE 单独跟踪 |
| lib60870 | `lib60870-iec104/` | IEC 104 | 内嵌 | 同上 |
| SNMP++ | `snmp++-3.4.8/` | SNMP | 内嵌 | 同上 |
| OpenSSL | `openssl-1.1.1k/` | TLS | 内嵌 | **1.1.1 已 EOL**，强烈建议升级 |
| zstd | `zstd/` | 压缩 | 内嵌 | 可升 |
| snappy | `snappy/` | 压缩 | 内嵌 | 可升 |
| libiconv | `libiconv-1.17/` | 字符集 | 内嵌 | 可改用系统 |
| libgo | `libgo/` | 协程（process/collect 可选） | 内嵌 | 与 ThreadPool/std::thread 并存 |
| handy | `handy/` | HTTP/事件（api_app、syswatch 用） | 内嵌 | 与 cinatra/asio 重叠 |
| ThreadPool | `ThreadPool/` | 线程池（strategy/process/nats） | 内嵌 | 收敛到单一抽象 |
| OpenXLSX | `OpenXLSX-0.3.3/` | Excel 读 | 内嵌 | 可升 |
| libxlsxwriter | `libxlsxwriter/` | Excel 写 | 内嵌 | 与 OpenXLSX 重叠 |
| rapidcsv | `cmake/rapidcsv.cmake` | CSV | 内嵌 | 可替换 |
| tinyexpr | `tinyexpr-0.1.0/` | 表达式 | 内嵌 | 可升 |
| fmt | `fmt-8.1.1/` | 格式化 | 内嵌 | 可升 |
| sol2 + lua | `sol2-3.2.2` + `lua-5.3.6` | 脚本（universe 驱动） | 内嵌 | 常规 |
| gperftools | `gperftools/` | 性能分析（main 中注释） | 内嵌 | 可选 |
| mosquitto | `mosquitto-2.0.14/` | MQTT；`north/bug.txt` 记录编译问题 | 内嵌 | 见 bug 备忘 |
| NATS | `nats/` | 北向消息 | 内嵌 | 与 gRPC 并存 |
| prometheus-cpp | `cmake/prometheus.cmake` | 指标 | 内嵌 | 可选 |
| abseil-cpp | `abseil-cpp/`（grpc 自带一份） | 工具库 | 内嵌 | 易重复 |
| tinyxml2 | `cmake/tinyxml2.cmake` | XML（excel_reader 用） | 内嵌 | 可升 |
| fineftp-server | `cmake/fineftp.cmake` | FTP（bnorth） | 内嵌 | 小众 |
| robin-hood-hashing | `robin-hood-hashing/` | hash map | 内嵌 header-only | — |
| gtest | `cmake/gtest.cmake` | 测试（未接 CI） | 内嵌 | 使用率低 |

**说明**：`third_party/cmdline` 被 `cmd/xboard/main.cpp` 以 `#include "third_party/cmdline/cmdline.h"` 引用（header-only）。

### 7.4 CI/CD 与构建矩阵

`.gitlab-ci.yml`：

```8:57:.gitlab-ci.yml
build-job:
  stage: build
  ...
    - cd KE_BUILD
    - make clean && make build -e PLATFORM=centos PACKAGES_MODEL=release TAG_VERSION=2.2.0
...
analysis-job:
  ...
    - if [ $CI_COMMIT_REF_NAME == "master" ];then
    ...
    -    cd KE_BUILD
    -    make clean && build-wrapper-linux-x86-64 --out-dir bw-outputs make build -e PLATFORM=centos PACKAGES_MODEL=release TAG_VERSION=2.2.0
    -    cd ..
    -    sonar-scanner
    - fi
```

- `GIT_STRATEGY: none`，不依赖 CI 默认 clone；
- build-job：在 runner 上 `cd /root/xboard.v2 && git checkout/pull && cd KE_BUILD && make build`；
- analysis-job：仅 master 分支跑 Sonar；
- **无单元测试 stage、无 `ctest`、无 artifact 上传描述**。

`sonar-project.properties`：`sonar.exclusions=third_party/**, syswatch/handy/**`。

### 7.5 打包与交叉编译

- **`KE_BUILD/`**：CI 假设存在该目录下的 Makefile 封装；**当前工作区无 `KE_BUILD` 目录**（被 `.cursorignore` 屏蔽），打包逻辑**不在仓库 CMake 顶层**，属外部构建体系。
- **`KE_BUILD_XPK/`**：仅在 `.cursorignore` 中列出；推断为 Ke 平台 XPK 离线/嵌入式包输出目录。
- **多架构**：`cmd/CMakeLists.txt` 用 `TargetArch` 对 armv5/armv7/arm64/x86_64 设不同 rpath/动态链接器（50–89 行），表明存在 **ARM/x86 交叉**；toolchain 由 `KE_BUILD` 侧控制。

### 7.6 全局反模式清单（★）

#### 7.6.1 依赖治理

- **大量第三方整树内嵌**（含 grpc 全树），体积大、升级与 CVE 审计成本高。
- **无 conan/vcpkg**，顶层无相关文件。
- **OpenSSL 1.1.1k 已 EOL**，安全风险需单独跟踪。

#### 7.6.2 同类设施并存

- **JSON**：nlohmann / rapidjson / xpack 同时出现。
- **并发**：libgo 协程 / ThreadPool / handy::EventBase / std::thread 并存。
- **HTTP/网络栈**：cinatra / asio / handy 重叠。
- **存储**：LevelDB / SQLite / MDBX / STXXL 并存。
- **IPC**：gRPC / NATS / 进程内插件 SO 多种方式并存；`internal/app/grpc` 存在但**未接 CMake**。
- **Excel**：OpenXLSX + libxlsxwriter 同时内嵌。

#### 7.6.3 代码卫生

- `.gitignore` 忽略了 `dist`、`KE_BUILD` 部分路径，但**未忽略 `.idea/`**（与 `git status` 一致）。
- `.cursorignore` 仅忽略 `KE_BUILD/`、`KE_BUILD_XPK/`，不解决 `.idea` 问题。
- **中文路径/文档**：`drivers/modbus/代码分析.md`、`代码分析2.md` 等，跨平台协作时需注意编码。
- **`bug.txt` / `north/bug.txt`** 长期问题与备忘堆积，易与 issue 跟踪脱节。

#### 7.6.4 构建/测试/静态检查

- 顶层 `CMakeLists.txt` 仅 `-Wall`，**无 `-Werror`**；sanitizer / clang-tidy 未在工程根启用。
- `# add_subdirectory(test)` 被注释，测试未接入默认构建。
- CI **无测试 stage**；Sonar 仅 master，依赖 build-wrapper。
- CLI 解析：主进程用 `cmdline + env + CombineConf`；备用 `cmd/*/main.cpp` 用 `cmdline + xpack` 直读，**重复模式、行为不一致**。

#### 7.6.5 文档与版权

- **仓库根无 `LICENSE`/`COPYING`**（各依赖自带许可证不代表产品自身许可）。
- **无根目录 `.editorconfig`**（仅 `third_party/grpc` 内有）。
- 存在多个"正在被废弃的事实"（`cmd/*/main.cpp` 未编、`internal/app/grpc` 未挂、`iec104` 旧栈未编、`RpcAppPlugin` 仅注释）而没有显式 deprecation 记录。

---

## 8. 设计问题汇总矩阵

按"影响域 + 严重度"汇总（严重度：🔴 严重 / 🟠 中等 / 🟡 轻度）。以下仅列跨章节归纳，细节见各章。

### 8.1 稳定性（会导致崩溃/线程消失/UB）

| # | 问题 | 位置 | 严重度 |
|---|------|------|-------|
| S1 | `PingpongCommandExecutor::Exec` / `PushValue` 对空 `brd` 未全路径判空 | `command_executor.cpp:518-526, 94-103, 624-636` | 🔴 |
| S2 | `SchedulerWorker` 线程 lambda catch 文案误导，真实异常被 `fail to bind thread to cpu` 盖住 | `scheduler_worker.cpp:91-105` | 🔴 |
| S3 | `SchedulerWorker` 末尾写命令 Exec 无 try/catch | `scheduler_worker.cpp:249-253` | 🟠 |
| S4 | `collect_thread_parm_[id]` 当 `id ≥ 150` 越界 UB | `scheduler_worker.h:40,74` | 🟠 |
| S5 | `AbstractAgent::Reset` 无锁遍历 `boards_` | `abstract_agent.cpp:211-233` | 🟠 |
| S6 | `MetricManager` detach 持久化线程 + 函数静态单例 → 进程退出/so 卸载竞态 | `spot_value_manager.cpp:247-315` | 🟠 |
| S7 | SOE lua 路径拼接顺序颠倒（SOE 板卡必然踩） | `scheduler_worker.cpp:261-275` | 🟠 |
| S8 | `SHRCenter` 迭代器 `erase` 与 `it++` 混用 UB | `shr_center.cpp:115-155` | 🟠 |
| S9 | `catch (const std::exception ex)` 按值切片 | `load_template.cpp:251` | 🟡 |
| S10 | `VirtualTransfer::Send / ComTransfer::Send` 对 `len==0` 语义与 TCP/UDP 不一致 | `virtual_transfer.cc:13-18`、`com_transfer.cpp:49-52` | 🟡 |
| S11 | `BlobPusherDestory` 赋值误写为比较（`if(*iter = bp)`） | `north_app.cc:361` 附近 | 🟠 |
| S12 | `PostUpdateProtocols` 赋值误写（`if (k.second = agent)`） | `collect_app.cc:1198-1202` | 🟠 |

### 8.2 性能（热路径锁/解析/复制）

| # | 问题 | 位置 | 严重度 |
|---|------|------|-------|
| P1 | `SpotValueManager` 全局大锁，非设备级分片 | `spot_value_manager.h:34-41, 72-76` | 🔴（高并发采集核心） |
| P2 | `ProcessApp::processFunc` 全局 `pushLock_` 串行化多队列入队 | `process_app.cc:318-330` | 🔴 |
| P3 | `Cmjson` 每次查询全文件 JSON decode | `cmjson.cc:45-46, 65-66` | 🟠 |
| P4 | `SHRCenter::UpdateResource` 大 JSON 一次进内存 | `shr_center.cpp:46-47` | 🟠 |
| P5 | Excel 模板 OpenXLSX 整表打开 + 逐行扫 | `load_template.cpp:59-62, 100-112` | 🟠 |
| P6 | `CollectApp::snapshotSpotValues_` 与 `SpotValueManager::spotValMap` 双重缓存，一致性开销 | `collect_app.cc:1652-1658, 2690-2745` | 🟡 |
| P7 | `Board`/`Spot` 热路径 `std::variant` 开销 | `board.h:28,69,95`、`spot.h:24` | 🟡 |

### 8.3 正确性（协议/数据/接口）

| # | 问题 | 位置 | 严重度 |
|---|------|------|-------|
| C1 | Modbus 异常帧未按 `0x80+code` 解析 | `modbus_packet.cpp:237-239, 282-284` | 🟠 |
| C2 | Modbus RTU CRC/粘包既有问题 | `modbus_packet.cpp:250-251` | 🟠 |
| C3 | MQTT QoS 参数接收但恒传 0 | `mqtt_client.cpp:1435-1441` | 🟠 |
| C4 | `EventConfir` 北向事件确认未实现 | `north_app.cc:344-347` | 🟠 |
| C5 | `ITransfer` 注释与 TCP `Recv` 返回值矛盾 | `transfer.h` vs `tcp_transfer.cc:448-481` | 🟡 |
| C6 | 错误码（`pkg/error`）与 `CommandStatus` 两套语义并行 | `error_code.h` vs `command.h:15-30` | 🟡 |

### 8.4 架构/可维护性

| # | 问题 | 严重度 |
|---|------|-------|
| A1 | `IAppContext` 空壳，各 app 靠 `dynamic_cast<AppManager*>` 取兄弟 app，抽象泄漏 | 🟠 |
| A2 | 单/多进程无显式开关；`cmd/*/main.cpp` 未编；`internal/app/grpc` 未挂 CMake；`RpcAppPlugin` / `NorthDataTransitRemote` 半成品 | 🔴（文档/运维歧义） |
| A3 | "四个 watchdog" 命名混乱（`internal/app/watchdog` 非 watchdog 服务） | 🟠 |
| A4 | TSDB "三引擎" 名实不符（时序只剩 LevelDB+file，MDBX 分支被注释） | 🟠 |
| A5 | iec104 / iec104new 双栈、OpenXLSX / libxlsxwriter 双写库、JSON 三库并存、HTTP/网络栈三库重叠、并发四模型并存 | 🟠 |
| A6 | 驱动 `#include "*.cpp"` 强制模板实例化，非常规链接 | 🟠 |
| A7 | 插件 ABI 使用 `std::string`/`std::variant`/`BoardInfo` 跨 so，主程序与插件必须同编译器同 STL | 🟠 |
| A8 | `FreeDrv` 普遍空壳，插件热卸载不安全 | 🟠 |
| A9 | 配置非原子写、无 inotify 热更 | 🟡 |
| A10 | `BoardInfo` 无 schema 版本号；CMDB 依赖 Excel 列约定 | 🟡 |
| A11 | `SHRCenter` 订阅粒度不按资源细分，全员广播 | 🟡 |

### 8.5 工程治理

| # | 问题 | 严重度 |
|---|------|-------|
| E1 | 第三方库整源码内嵌（含 grpc 全树），OpenSSL 1.1.1k 已 EOL | 🔴 |
| E2 | 无 LICENSE、无 `.editorconfig`、无 clang-tidy / sanitizer | 🟡 |
| E3 | CI 无 test stage、gtest 目录整体被注释、用例引用缺失头文件 | 🟠 |
| E4 | `.idea/` 未 ignore；中文路径 / `bug.txt` 墓地式堆积 | 🟡 |
| E5 | `KE_BUILD` / `KE_BUILD_XPK` 外部打包体系与仓库 CMake 双套 | 🟠 |

---

## 9. 既有文档导航

| 文档 | 路径 | 时效性/价值 |
|------|------|-------------|
| 本文（新） | `xboard-architecture.md` | **当前事实**：模块/线程/数据流/设计问题清单，2026-04 基于只读 recursive 分析 |
| `bug.txt` | 根 | 采集/Agent/Transfer 设计债务与 TODO，**偏"笔记墓地"**，无版本锚点，需核对当前代码 |
| `north/bug.txt` | `north/` | 北向/MQTT/mosquitto/Ke 平台联调备忘，**运维向**，部分可能过时 |
| `drivers/modbus/代码分析.md` | `drivers/modbus/` | **Modbus/foundation 线程模型与缺陷**长文。§2 已做交叉比对：部分已修（Exec/Work try-catch、Concurrency(0) 唤醒），部分仍存在（日志文案、末尾写命令 try-catch、Reset 锁、Exec brd 判空） |
| `drivers/modbus/代码分析2.md` | `drivers/modbus/` | **生产 commit f9a0943c 故障回溯**与两个关键修复 commit（`597db3042`、`4e1f798a8`）对照表，**排障/升级决策价值最高**，读时需核对当前 HEAD |
| `drivers/foundation/src/command_executor.cpp` 等源码 | `drivers/foundation/` | 改动频繁，所有本文 §2 的 `file:line` 引用以阅读时版本为准 |

---

## 10. 待后续深挖

基于时间/精力，以下点尚未在本轮展开，留作后续补充：

1. **`TcpTransfer` 的 `.cc` 在本 workspace 是否完整**（TCP keepalive、双 IP 切换、cancel eventfd 的细节随版本迭代）——`pkg/iotransfer/tcp/tcp_transfer.cc` 已阅读但未做行级穷举。
2. **北向/TSDB 插件内从 `IQueue` 消费到 MQTT publish / LevelDB put 的完整函数调用链**（需进入各插件源码深挖）。
3. **`internal/pkg/proto/*.proto` 的消息族**——gRPC 生成物不在仓库中，需以构建期产物为准。
4. **`KE_BUILD` / `KE_BUILD_XPK` 外部打包脚本**——不在仓库内，需与运维系统对接。
5. **`CollectApp` 中 CMDB → 设备加载的 tick 调度器细节**（`collect_main_thread_` 任务队列的背压与优先级）。
6. **`ProcessApp` 的协程模式（`LIBGO`）与普通线程池模式在性能/调度上的差异**。

---

*本文档自动生成自 6 个并行子 agent 的只读分析结果（2026-04），最终由主 agent 合并整理。所有 `file:line` 引用均以当时仓库工作区为准，阅读时请对照实际源码核验。*
