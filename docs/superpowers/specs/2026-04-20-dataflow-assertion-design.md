# 数据流断言方案设计（xboard E2E）

**日期**：2026-04-20
**作者**：e2e team
**状态**：approved，可实施

## 1. 背景与问题陈述

xboard 是"采集轮询 → 多级缓存 → 节流过滤 → 异步 fan-out → 北向编码"的数据流管道。物联网采集场景下，`assertEquals(value, 1.20)` 一定会失败：

- 启动瞬态：冷启动可能返回 `"-"` 或被 `UnKown` 过滤
- 合理陈旧：断线后 `collect_rule="new"` 保留旧值 + `quality=OldData` 是设计行为
- 真实毛刺：解析失败哨兵 `-99998.0`、队列满丢弃、PB 反序列化失败等

断言方案必须能**精确分辨**这三类现象。

## 2. xboard 的 4 条独立输出路径

根据 `architecture.md` 与源码走查，xboard 实际有 4 条独立的对外输出：

```mermaid
flowchart LR
    Drv[driver]
    SVM[(SpotValueManager spotValMap)]
    CF[CollectApp PushValue]
    Snap[(snapshotSpotValues_)]
    PQ[(ProcessApp Queue fan-out)]
    H1[HTTP /value]
    H2[HTTP /collect/value]
    MQ[MQTT xlink v1 SN PushValue]
    NT[NATS subject xboard]

    Drv -->|PushValue| SVM
    SVM --> CF
    CF --> Snap
    CF --> PQ
    SVM -.-> H1
    Snap -.-> H2
    PQ --> MQ
    PQ --> NT
```

**污染源清单**：
- 冷启动：`spot->lastValue_ = "-"`，设备 status=`UnKown` 被 `CollectApp::PushValue` 丢弃
- 首次失败：`lastValue_ = break_off_value_`（默认 `"-"`）
- `collect_rule="new"` 持续失败：继续输出旧值 + `quality=OldData`
- 解析失败硬编码哨兵：`-99998.0`
- Universe Lua `sts==0` 整包不推；缺字段用 `defaultLuaVal` 填
- `checkSpotValueIsSend` 节流：值不变 + 未过间隔 → 不推
- 无 seq 字段、多线程采集 → 时间戳不保证严格单调
- MQTT QoS 实际恒为 0、NATS 无 JetStream → 断开期间丢包
- 两套独立缓存（`spotValMap` vs `snapshotSpotValues_`）异步

## 3. 核心设计：三方对账

```mermaid
flowchart TB
    subgraph Intent [测试脚本 intent.jsonl]
        I1["T0 set rid X value 1.20"]
    end
    subgraph SimTrace [simctl sim.jsonl]
        S1["T0.002 point_changed rid X new 1.20"]
        S2["T0.8 response rid X returned 1.20"]
    end
    subgraph XboardOut [xboard.jsonl 4 通道]
        X1["T1.2 http-value rid X value 1.20"]
        X2["T7.8 http-value rid X value -99998"]
    end
    AE[断言引擎 asserter]
    Verdict[三方 verdict]

    Intent --> AE
    SimTrace --> AE
    XboardOut --> AE
    AE --> Verdict
```

**能分辨的三类异常**：
- `intent ≠ sim.actual` → **sim 自己有 bug**
- `sim.actual ≠ xboard.output`（超出容差窗口）→ **xboard 真 bug**
- 值对但 quality/status 错 → **xboard 契约 bug**

## 4. 断言金字塔：六层

| 层 | 名称 | CI 门禁 | Nightly |
|---|---|---|---|
| L1 | Smoke reachability（期望值是否至少出现过） | 必须 pass | 必须 pass |
| L2 | Functional equality（稳态窗口值相等） | 必须 pass | 必须 pass |
| L3 | Quality contract（quality/status 位转移） | warn | 必须 pass |
| L4 | Ordering（timestamp 非递减） | 必须 pass | 必须 pass |
| L5 | Cross-channel parity（4 通道一致） | 必须 pass | 必须 pass |
| L6 | Statistical robustness（毛刺率 / 收敛延迟分布） | skip | 必须 pass |

**时序对齐策略**：
- 每个测点读 `scanInterval`
- `convergence_window = max(2 × scanInterval, 3s) + north_push_interval`
- 窗口内只校验 quality ∈ 合法瞬态集合；窗口外严格校验 value

## 5. 实现方案：Go 一体化

- 扩展 `e2e/simulators`：新增 `internal/trace` 包，`cmd/simctl` 加 `--trace-out` flag，各协议插件通过 `trace.Writer` 记录 `response`、`point_changed`、`fault_injected`
- 新增 `e2e/asserter/`：独立 Go module + cobra CLI
  - `internal/collector/`：MQTT/NATS 订阅 + HTTP 轮询
  - `internal/engine/`：L1-L6 判官
  - `internal/model/`：统一 event schema + 时序对齐算法
- 新增 `e2e/testcases/`：Go 测试用例框架
- 扩展 `e2e/tools/pointtable2xlsx`：`Sim` 中加 `scanInterval` 字段，emit 时带进 `.sim.json`

## 6. 数据结构

### 6.1 sim.jsonl

```json
{"ts":1735890001.234,"src":"sim","event":"point_changed","rid":"modbus-dev1-spot1","address":"0x03/40001","newValue":"1.20","reason":"baseline_load"}
{"ts":1735890001.876,"src":"sim","event":"response","proto":"modbus","address":"0x03/40001","returnedValue":"1.20","faultApplied":null}
{"ts":1735890005.100,"src":"sim","event":"fault_injected","scope":"modbus","profile":{"errorRate":2000,"delayMs":50}}
```

### 6.2 intent.jsonl

```json
{"ts":1735890000.000,"src":"intent","step":1,"action":"set_baseline","expect":{"convergeWindowS":10}}
{"ts":1735890005.000,"src":"intent","step":2,"action":"inject_fault","target":"modbus","profile":{"errorRate":2000},"expect":{"qualityBecomes":"Invaild","withinS":5}}
```

### 6.3 xboard.jsonl

```json
{"ts":1735890001.500,"src":"http-value","rid":"modbus-dev1-spot1","value":"1.20","quality":0,"status":0,"xbTsMs":1735890001234}
{"ts":1735890001.550,"src":"mqtt","rid":"modbus-dev1-spot1","value":"1.20","quality":0,"status":0,"topic":"xlink/v1/SN/bizmod.UpSide/PushValue"}
```

## 7. 运行模式

- **CI 门禁**：≤ 5 min/用例，L1+L2+L4+L5 强制，L3/L6 warn，JUnit + summary.json
- **Nightly 长稳**：24-72h，L1-L6 全开，Poisson 注入，HTML 时间轴 + 统计分布图

## 8. 目录结构

```
e2e/
  simulators/
    internal/trace/            新增：统一 event writer
    cmd/simctl/                扩展：--trace-out flag
  asserter/                    新增
    cmd/asserter/main.go
    internal/{collector,engine,model,report,intent}/
  testcases/                   新增
    modbus_basic_test.go
  tools/pointtable2xlsx/       扩展 scanInterval 字段
docs/superpowers/specs/        本文件
```

## 9. 开放事项

- L5 parity 的时钟对齐使用 asserter 侧 receive_ts（xboard 自身时钟不一定准）
- L6 统计阈值先手写保守阈值，积累样本后再自动拟合
- `.sim.json` 补 `expectedQualityOnFault` 字段（显式胜于隐式）

## 10. 验收

- [ ] simctl 各协议插件产出规范 sim.jsonl
- [ ] asserter 能订阅 MQTT/NATS + 轮询 HTTP，合并为统一 trace
- [ ] L1-L6 各判官独立可测
- [ ] CI 片段能在 GitHub Actions 运行 modbus-basic 用例
- [ ] Nightly 报告 HTML 时间轴能打开
