# asserter — xboard 数据流断言引擎

`asserter` 是 xboard E2E 测试体系的"裁判员"。它把 xboard 对外发布的
四条输出通道（HTTP `/value`、HTTP `/collect/value`、MQTT、NATS）统一
抓成 `xboard.jsonl`，再和模拟器埋点产出的 `sim.jsonl`、测试脚本写入
的 `intent.jsonl` 做三方对账，通过 L1～L6 六层断言金字塔给出确定性
判决。

完整设计背景见
[`docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md`](../../docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md)。
如果只是想快速接入，直接看本文即可。

---

## 1. 它解决的问题

物联网采集系统的典型坑点：

- 刚启动时 xboard 可能先输出 `0` 或 `UnKown`，几秒后才收敛到真值；
- 偶发一帧脏值（比如 `999` 或 `-99998`）混在正确数据里；
- MQTT/NATS 是 QoS 0 / Core 级，本来就允许丢包；
- 四条输出通道分别走不同缓存，彼此之间会有 1～2s 的抖动；
- 模拟器自己也可能有 bug，不能拿它当绝对真值。

传统 CRUD 测试的"一次调用拿一个返回值"断言不够用，必须按时间窗和层
级分级处理。`asserter` 就是这一套规则的实现。

三方对账模型：

```
intent.jsonl  — 测试脚本说"我想让 TEMP 稳定在 42.0"
sim.jsonl     — 模拟器实际回了什么请求、改了哪些值
xboard.jsonl  — xboard 四条通道实际报给了下游什么
```

任何一条偏离，都会被定位到是"测试写错了"、"模拟器有 bug"还是
"xboard 真出问题了"。

---

## 2. 快速上手

前提：xboard、模拟器（`simctl`）、MQTT/NATS 已在本机就绪。

```bash
# 1) 构建
cd e2e/asserter
go build -o bin/asserter ./cmd/asserter

# 2) 启动 collector，开始抓 xboard 的四路输出
bin/asserter start \
  --case demo \
  --trace-out /tmp/xboard.jsonl \
  --http-base http://127.0.0.1:8990 \
  --http-rid TEMP --http-rid VOLT \
  --mqtt-url tcp://127.0.0.1:1883 \
  --nats-url nats://127.0.0.1:4222 &

# 3) 运行你的测试脚本（例如 e2e/testcases/modbus-basic），
#    它会写 /tmp/intent.jsonl 并通过 simctl 控制面改变 sim 状态。

# 4) 收集完毕后，停掉 collector 并做判决
kill %1
bin/asserter verify \
  --case demo \
  --sim-trace   /tmp/sim.jsonl \
  --intent      /tmp/intent.jsonl \
  --xboard-trace /tmp/xboard.jsonl \
  --sim-doc     ./modbus-basic.sim.json \
  --layers L1,L2,L4,L5 \
  --mode ci \
  --reports-dir /tmp/reports
```

verify 退出码即判决：`0` 通过，非零代表有阻塞级 finding。产物写在
`/tmp/reports/demo/` 下（见第 5 节）。

---

## 3. 命令

### `asserter start`

在 SIGTERM/SIGINT 之前持续订阅/轮询四条通道，每条消息落一行到
`xboard.jsonl`。

| 参数 | 说明 | 默认 |
|------|------|------|
| `--case` | case id，仅用于日志 | `""` |
| `--trace-out` | 输出 jsonl 路径（必填） | — |
| `--log-level` | `info` \| `debug` | `info` |
| `--http-base` | xboard HTTP 基址，留空则不启 HTTP collector | `""` |
| `--http-rid` | 要轮询的 rid（可重复） | — |
| `--mqtt-url` | MQTT broker URL，留空则不启 MQTT collector | `""` |
| `--mqtt-topic` | MQTT 订阅模式 | `xlink/v1/+/bizmod.UpSide/PushValue` |
| `--nats-url` | NATS URL，留空则不启 NATS collector | `""` |
| `--nats-subject` | NATS subject | `xboard` |
| `--config` | YAML 配置（预留，当前 CLI flag 已够用） | — |

至少需要提供一条通道的连接参数，否则启动失败。

### `asserter stop`

向由 `start` 写出的 pidfile 发信号，做优雅停机（当前为占位实现，
推荐直接 `kill` collector 进程）。

### `asserter verify`

读三份 trace，跑选定层的断言，写报告。

| 参数 | 说明 | 默认 |
|------|------|------|
| `--case` | case id（报告目录名，必填） | — |
| `--xboard-trace` | `xboard.jsonl` 路径（必填） | — |
| `--sim-trace` | `sim.jsonl` 路径 | `""` |
| `--intent` | `intent.jsonl` 路径 | `""` |
| `--sim-doc` | `.sim.json` 路径，用来读 `scanInterval` 计算收敛窗 | `""` |
| `--layers` | 要跑的层，逗号分隔 | `L1,L2,L4,L5` |
| `--mode` | `ci` \| `nightly` | `ci` |
| `--reports-dir` | 报告输出根目录 | `reports` |
| `--rel-tol` | 数值比较的相对容差 | `1e-4` |
| `--north-push-interval-ms` | 北向插件推送间隔，用于估算收敛窗 | `1000` |

退出码：有任意 `SevError`/`SevFatal` 的 finding 即非零。

---

## 4. 六层断言金字塔

| 层 | 检查内容 | CI | Nightly |
|----|----------|----|---------|
| L1 | **可达性**：`intent` 中每个 `(rid, value)` 是否在每条启用通道、至少一个稳态窗口里出现过 | 必跑 | 必跑 |
| L2 | **功能等价**：稳态窗口内 xboard 每一帧的值是否等于 oracle（`sim.NewValue` 优先于 `intent.set-value`），支持相对容差 | 必跑 | 必跑 |
| L3 | **质量契约**：稳态期要求 `quality=Good, status=Normal`；故障注入期要求 `quality` 非 Good（防止缓存冷数据伪装成新鲜数据） | warn | 必跑 |
| L4 | **时序单调**：同一 `(rid, channel)` 的 xboard 自报时间戳 `XBTsMs` 必须非递减 | 必跑 | 必跑 |
| L5 | **跨通道一致**：同一 rid 在稳态窗口内、允许的 skew 内，四条通道值必须一致 | 必跑 | 必跑 |
| L6 | **统计鲁棒性**：毛刺率、冷启收敛延迟、故障恢复 P99 延迟 | 跳过 | 必跑 |

稳态窗口定义：`max(2 × scanInterval, 3s) + north_push_interval`。
case 开始、故障注入起止的左右 window 都被判定为"瞬态区"，不计入
L1/L2/L3/L5；只有 L4 时序检查在全时段生效。

---

## 5. 输入与输出

### 三份 trace 的 schema

所有 trace 都是 JSONL（一行一个 `model.Event`），关键字段：

```json
{
  "ts": 1729406400.123,      // 单位秒，float
  "src": "xboard",           // sim | intent | xboard
  "event": "collect",        // 通道/动作标签
  "rid": "TEMP",
  "value": 42.0,             // intent/xboard 优先
  "newValue": 42.0,          // sim 用
  "returnedValue": 42.0,     // sim 用，对比"模拟器回了什么"
  "channel": "http-value",   // xboard 专用：http-value | http-collect | mqtt | nats
  "quality": "Good",         // xboard 专用
  "status": "Normal",        // xboard 专用
  "xbTsMs": 1729406400123,   // xboard 自报时间戳
  "extra": { ... }
}
```

`EffectiveValue()` 在比较时按 `Value > ReturnedValue > NewValue` 取值。

### 报告产物

verify 会在 `--reports-dir/<case>/` 下写：

```
junit.xml       # 每个 finding 一条 <testcase>/<failure>，CI 可直接消费
summary.json    # 机器可读的 verdict + 每层 finding 计数
timeline.html   # 浏览器直接打开，intent/sim/xboard 三条泳道对照
```

`summary.json` 结构：

```json
{
  "case": "modbus-basic",
  "mode": "ci",
  "passed": false,
  "counters": { "l1_missing": 1, "l2_mismatch": 3, ... },
  "findings": [
    { "layer": "L2", "severity": "error", "rid": "TEMP",
      "channel": "mqtt", "ts": 1729406401.2, "message": "..." }
  ]
}
```

---

## 6. 目录结构

```
cmd/asserter/            cobra 入口（start / stop / verify）
intent/                  intent.jsonl 的公开 schema，供测试框架复用
internal/
  collector/             HTTP 轮询 / MQTT 订阅 / NATS 订阅
  model/                 Event 统一 schema、时序对齐、JSONL 读写、值比较
  engine/                加载器 + L1..L6 层实现 + 稳态窗计算
  report/                JUnit XML / summary JSON / timeline HTML 生成
configs/
  default.yaml           默认 collector 接线（供 --config 预留）
docs/
  ci.md                  GitHub Actions / GitLab CI / make 片段，按需拷贝
```

---

## 7. 和其它 E2E 组件的关系

```
                      ┌───────────────────────────┐
    点表 xlsx ─────►  │ pointtable2xlsx           │ ──► <case>.sim.json
                      └───────────────────────────┘         │
                                                            ▼
┌──────────────┐   PUT /v1/points   ┌──────────────────┐   scanInterval
│ testcases/   │ ─────────────────► │ simctl (protocol │◄──┘
│ <case>_test  │                    │  plugins + ctrl) │
│ (framework   │ ◄──── sim.jsonl ── └──────────────────┘
│  DSL)        │       intent.jsonl     ▲
└──────────────┘                        │ Modbus/SNMP/...
        │                               │
        │ go test 启动 & 调用          ▼
        │                        ┌─────────────┐
        ├──────────────────────► │  xboard     │
        │                        └─────────────┘
        │                               │ HTTP / MQTT / NATS
        ▼                               ▼
   asserter verify  ◄────── asserter start ─────── xboard.jsonl
```

- 点表由 `pointtable2xlsx` 负责生成 `.sim.json`，其中 `scanInterval`
  字段是 asserter 计算收敛窗的关键。
- `e2e/simulators/simctl` 通过 `--trace-out` 写 `sim.jsonl`。
- `e2e/testcases/framework` 的 `harness` 包封装了 intent 发射 +
  simctl 控制面调用，Go 用例直接用它写脚本。
- `e2e/testcases/modbus-basic/` 是参考实现（冷启 → 正常 → 故障 →
  恢复 → 再次推送）。

---

## 8. 在 CI 里接入

[`docs/ci.md`](./docs/ci.md) 里有三套可直接拷贝的模板：GitHub
Actions、GitLab CI、本地 `make verify`。要点：

| 场景 | 模式 | 层 | 频率 | 阻塞策略 |
|------|------|----|------|----------|
| PR 门禁 | `ci` | L1/L2/L4/L5 | 每 PR | SevError 阻塞合并 |
| 夜间长跑 | `nightly` | L1-L6 | 每日 02:30 | 仅 SevFatal 阻塞；SevError/Warn 发飞书告警 |
| 本地 smoke | `ci` | L1/L2 | 按需 | 开发者手动判断 |

---

## 9. 本地开发

```bash
cd e2e/asserter
go build ./...
go test ./... -count=1
```

对应三个模块都应绿：

- `e2e/asserter` — 本包
- `e2e/testcases/framework` — 测试 DSL
- `e2e/testcases/modbus-basic` — 首个 MVP 用例（默认 skip，
  设置 `XBOARD_E2E=1` 后才真跑）

---

## 10. 已知限制

- `asserter stop` 目前是占位，建议直接向 `start` 进程发 SIGTERM。
- MQTT collector 默认假设 payload 是 JSON；xboard 实际线上是
  Protobuf，接入时需要把 `.proto` 编译进来再切换 payload 解析路径
  （预留 TODO，已在 `collector/mqtt.go` 标注）。
- `--config` 读 YAML 的路径暂未实现，所有接线仍走 CLI flag。
- Windows 下的 `run.ps1` 等价脚本未编写；Windows 环境需要手动启
  动三路 sidecar 后再跑 `go test`。
