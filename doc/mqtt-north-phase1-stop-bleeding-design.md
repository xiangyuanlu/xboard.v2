# 阶段一：xboard 单边止血 —— 改动与方案设计

## 1. 背景与目标

`doc/mqtt-north-reconnect-upload-discussion.md` 指出：大量 xboard 在重连时
会**无条件全量推送资源 + 历史补偿**，把"连接、注册、点表同步、实时值恢复、
历史补偿"五件事耦合在一条路径上，导致 KE 侧瞬时洪峰。

阶段一的目标是**仅修改 xboard、不依赖 KE 改动**，先把出血点止住：

1. 重连/重启时不再无脑全量推送资源（已有：资源增量同步状态机）。
2. 修掉会导致重复触发全量推送的逻辑缺陷（Monitor 误触、非标准注册路径漏门控）。
3. 把历史补偿洪峰削峰（启动抖动 + 单条速率限制）。
4. 修正 `PushToServer` 忽略 QoS 参数的实现缺陷，为后续启用 QoS1 做准备。
5. 对齐事件断点缓存与测点值断点缓存的行为（可配置开启）。

### 设计原则（与工作区规则一致）

- **默认不改变现行行为**：所有会改变现网运行特征的削峰/持久化能力都通过
  配置项开关，默认关闭（等价当前行为）；纯缺陷修复（QoS 形参、Monitor 误触、
  非标准路径门控）直接生效，因为它们要么不改变可观察行为，要么是与现有标准
  路径对齐的正确性修复。
- 不引入双轨逻辑：复用已有的 `ResourceSyncState`、`m_PushDev`、断点续传机制，
  只做最小增量。

---

## 2. 已完成部分（资源增量同步，前序回合已落地）

| 文件 | 说明 |
| --- | --- |
| `north/mqtt/resource_sync_state.{h,cpp}`（新增） | 资源指纹持久化状态机，支持 `BuildDiff` / `ReplaceSnapshot` / `ApplyUploadedResources` |
| `north/util/north_define.h` | 新增 `ResourcePullMode{FullRefresh,ReconnectCheck}`、`resourceSyncMode`、`resourceSyncStatePath` |
| `north/mqtt/mqtt_client.{h,cpp}` | `ResourceQueueItem`、`BeginResourcePull`、`IsResourceSyncReady` 等；`PushResource`/`ProccessResource` 接入增量与提交时机 |
| `north/mqtt/mqtt_center.{h,cpp}` | `NotifyXwebPushResource(mode)`；`FullRefresh` 才 `ClearResource`；解析新配置 |
| `north/mqtt/CMakeLists.txt` | 加入 `resource_sync_state.cpp` |

> 资源增量同步仅在 `resourceSyncMode == "incremental"` 时启用，默认 `full`，
> 行为与改动前一致。

---

## 3. 本次新增改动清单

### 3.1 修改文件

| 文件 | 改动点 |
| --- | --- |
| `north/util/north_define.h` | `TNorthOption` 新增 4 个阶段一配置字段及默认值、`ToString` |
| `north/mqtt/mqtt_center.cpp` | `TransterOption` 解析 4 个新配置字段 |
| `north/mqtt/mqtt_client.h` | 新增 `m_resourcePushInFlight` 等成员与持久化/查询方法声明 |
| `north/mqtt/mqtt_client.cpp` | S1/S3/S4 + QoS 修复 + S6 + S2/S5 实现 |

### 3.2 新增文件

| 文件 | 说明 |
| --- | --- |
| `doc/mqtt-north-phase1-stop-bleeding-design.md` | 本设计文档 |

---

## 4. 配置项（`XnorthOption.option` JSON）

| 字段 | 类型 | 默认 | 含义 | 不配置时行为 |
| --- | --- | --- | --- | --- |
| `persistPushState` | bool | `false` | 持久化"已全量推送"标记，进程重启后若已推送过且无变化则不重复全量推送 | 与现状一致：每次进程启动后首次连接都会全量推送 |
| `historyReplayDelayMaxMs` | int | `0` | 加载断点续传缓存前的随机抖动上限（毫秒），`>0` 时在 `[0, max]` 内随机延迟，削平多机同时回放历史的洪峰 | `0` = 立即回放（现状） |
| `historyReplayMinIntervalMs` | int | `0` | 历史数据逐条发送的最小间隔（毫秒），`>0` 时每条之间至少间隔该值 | `0` = 沿用原 succDelay 逻辑（现状） |
| `cacheEventOnBreak` | bool | `false` | 断线时是否把事件写入断点缓存（与测点值缓存对齐） | `false` = 事件不写缓存（现状，原代码该处被注释） |

> 说明：`persistPushState=true` 存在一个已知风险——若 KE 侧未持久化资源表，
> xboard 重启后跳过全量推送会导致 KE 缺数据。该风险在原讨论文档已记录，
> 兜底依赖 KE 主动下发 `GetResource`（`GetResource` 路径会调用
> `ResetResourceSyncState()` 清除持久化状态并强制全量）。因此该项默认关闭，
> 由现场按 KE 能力决定是否开启。

状态文件路径：
- 资源增量指纹：`resourceSyncStatePath`，默认 `/opt/data/resourceSync/<id>.json`
- 全量推送标记：与上同目录的 `/opt/data/resourceSync/<id>.pushstate.json`

---

## 5. 各改动点详细设计

### S1 —— 非标准注册路径补门控
`MqttClient::UnStandardStep()` 在非标准 KE 注册成功后**无条件**触发资源推送，
与标准 `OnConnect` 路径（`if (!IsPushedDev())` 门控）不一致，重复注册会重复
全量。改为同样以 `IsPushedDev()` 门控；未推送过时按 `IsResourceSyncReady()`
选择 `ReconnectCheck` 或 `FullRefresh`。属正确性对齐，直接生效。

### S3 —— Monitor 误触修复（in-flight 标记）
现状：`Monitor` 在 `!IsNotifyWebDev() || GetAllResourceSize()==0` 时，等 60s 后
若仍"未推送"就**清空队列并重新通知全量**。但资源推送是 xweb 异步分批送来的，
在推送进行中（已 `BeginResourcePull` 但尚未收到 `@EOF`）`GetAllResourceSize()`
可能为 0，造成误判 → 清空 + 重新全量，放大洪峰。

新增 `std::atomic<bool> m_resourcePushInFlight`：
- `BeginResourcePull()` 置 `true`；
- 资源 `@EOF` 处理完成（成功/重试结束）、重连检查无变化、推送失败重置时置 `false`；
- `Monitor` 的触发条件追加 `&& !IsResourcePushInFlight()`，推送进行中不再误触。

### S4 —— 持久化全量推送标记（`persistPushState`）
- 构造时若 `persistPushState`：读取 `<id>.pushstate.json`，用其值初始化 `m_PushDev`；
- `SetPushedDev()`：若 `persistPushState`，写回文件（原子写）；
- `ResetResourceSyncState()`（`GetResource`/`RefreshOption` 触发）：删除标记文件，
  保证 KE 主动要全量时一定重新全量。
- 默认关闭，行为不变。

### QoS 形参修复
`PushToServer(void*, len, topic, Qos, retained)` 实现里写死
`mosquitto_publish(..., 0, false)`，**忽略形参**。修复为使用 `(int)Qos` 与
`retained != 0`。当前所有调用方均传 `0`，故可观察行为不变，但为阶段二/三启用
QoS1（KE 支持标准 PUBACK 后）打好基础。属缺陷修复，直接生效。

### S6 —— 事件断点缓存对齐（`cacheEventOnBreak`）
`ProccessEvent()` 中发送失败后的 `WriteBreakCache` 被注释，事件在断线期间会丢。
改为 `if (m_option->needBreakCache && m_option->cacheEventOnBreak) WriteBreakCache(...)`，
与测点值缓存对齐。默认 `false`，不改变现状（需现场评估磁盘占用后开启）。

### S2 —— 历史回放启动抖动（`historyReplayDelayMaxMs`）
`LoadBreakCache()` 启动的回放线程在调用 `ReadBreakCache()` 前，若
`historyReplayDelayMaxMs>0`，随机 sleep `[0,max]` ms，并在 sleep 后重新检查
`m_run/IsConnect/IsReg`。让大批设备的历史补偿在时间上摊开。默认 `0` 不延迟。

### S5 —— 历史回放单条速率限制（`historyReplayMinIntervalMs`）
`ReadBreakCache()` 每成功发送一条历史数据后，若
`historyReplayMinIntervalMs>0`，额外 sleep 该间隔，限制单机历史上行速率。
默认 `0` 沿用原 `succDelay` 逻辑。

---

## 6. 验证方式

- 编译：单独编译 `resource_sync_state.cpp`、`mqtt_client.cpp`、`mqtt_center.cpp`
  目标对象文件，确认无语法/链接符号错误（整体 `mqtt_northor` 链接受 `platform_pkg`
  既有问题阻塞，与本改动无关）。
- 行为：
  - 默认配置（不带新字段）：与改动前完全一致。
  - `persistPushState=true`：重启后无变化不再全量；`GetResource` 后强制全量。
  - `historyReplayDelayMaxMs=300000`：回放起始被随机推迟。
  - `cacheEventOnBreak=true`：断线期间事件入缓存，重连后回放。

---

## 7. 不在本阶段范围（留待阶段二/三）

- KE 侧主动调度 / 注册令牌限流（需 KE 改动）。
- 实时值恢复与历史补偿的彻底解耦（需协议层配合）。
- QoS1 的实际启用（需 KE 标准 PUBACK 完成联调）。
