# XBoard v2 E2E MVP 落地执行说明书

> **定位**：把本目录下的全部 E2E 产出——`point-tables/`、`tools/pointtable2xlsx/`、
> `simulators/`（`simctl`）、`asserter/`、`testcases/`——串成一条可执行闭环。
>
> **受众**：接手 E2E 工程的开发/测试/SRE。读完本文能从 0 跑通 `modbus-basic`
> 样例，并按同一个流程扩展到其它协议 / 其它场景。
>
> **配套文档**：
> - 要测什么、判据是什么 → [`E2E-MVP.md`](E2E-MVP.md) 与 [`E2E-测试方案.md`](E2E-测试方案.md)
> - 前置资产从哪来 → [`E2E-前置资产清单.md`](E2E-前置资产清单.md)
> - 数据流断言的设计动机与数学基础 → [`../docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md`](../docs/superpowers/specs/2026-04-20-dataflow-assertion-design.md)
>
> **本文只回答一个问题**：手上有了那些组件，**要敲哪些命令、按什么顺序**，才能把一条 E2E 用例从"写点表"跑到"CI 输出 JUnit"。

---

## 0. 先看全景图

```
┌──────────────────────┐        ┌──────────────────────────┐
│  point-tables/       │  JSON  │ tools/pointtable2xlsx    │
│   examples/*.json    │ ─────► │   ptx validate           │
│   schema/*.json      │        │   ptx generate           │
└──────────────────────┘        └────┬─────────────────────┘
                                     │
           ┌─────────────────────────┼─────────────────────────┐
           │                         │                         │
           ▼                         ▼                         ▼
  <boardType>.xlsx           <caseID>.sim.json         manifest.json
       │                           │                         │
       │ LoadFromExcel             │ --points                │ CI artifact
       ▼                           ▼                         (点表↔用例反查)
  ┌──────────────┐          ┌──────────────────────┐
  │   xboard     │ ◄─采集── │ simulators/simctl    │
  │ (SUT)        │          │  modbus/snmp/...     │
  └──────┬───────┘          │  --trace-out sim.jsonl│
         │                  │  ctrl http :7600/v1/*│
         │ 四路输出           └────────┬──────────────┘
         │ HTTP/value                  │
         │ HTTP/collect/value          │ PUT /v1/points
         │ MQTT                        │ POST /v1/inject
         │ NATS                        │
         ▼                             ▲
  ┌────────────────────┐               │
  │ asserter start     │ ─► xboard.jsonl
  │  (4 路 collector)  │               │
  └──────────┬─────────┘               │
             │                         │
             │                         │ 调用 simctl / 发 intent
  ┌──────────▼────────────┐    ┌──────▼──────────────────┐
  │ asserter verify       │ ◄──│ testcases/framework      │
  │  三方对账 L1-L6       │    │  harness.Start / SetValue│
  │  junit / summary /    │ ◄──│  intent.jsonl            │
  │  timeline             │    └──────────────────────────┘
  └───────────────────────┘
```

### 每一块是谁 / 干什么

| 模块 | 职责 | 落盘位置 | 关键入口 |
|------|------|----------|----------|
| `point-tables/` | 点表 JSON 源（人维护的唯一真源） | `examples/NN-<proto>-*.json` | 手写 |
| `tools/pointtable2xlsx/` | 把 JSON 渲染成 `.xlsx` + `.sim.json` + `manifest.json`，附带 schema 校验 | 生成物入 `point-tables/generated/`（`.gitignore`） | `ptx generate / validate / inspect` |
| `simulators/` (`simctl`) | Go 静态二进制 + 协议插件（modbus/snmp/santak/lecs）；读 `.sim.json`，跑协议服务端，支持 HTTP 控制面故障注入 | `e2e/simulators/bin/simctl` | `simctl modbus --points ... --ctrl-addr ... --trace-out ...` |
| `asserter/` | 抓 xboard 四路输出写 `xboard.jsonl`；和 `sim.jsonl`+`intent.jsonl` 做三方对账 | `e2e/asserter/bin/asserter` | `asserter start / verify` |
| `testcases/framework/` | Go 测试 DSL（`harness.Case`），把"想让 SUT 干什么"记成 `intent.jsonl`，并驱动 simctl | 库形式，被每个 case 引用 | `harness.Start(t, opts)` |
| `testcases/<case>/` | 具体场景脚本（Go test + `run.sh` 编排） | `e2e/testcases/modbus-basic/` 作为参考实现 | `./run.sh` |

### 三条 trace 的含义

```
intent.jsonl  —— 测试脚本宣言："我要把 TEMP 设成 42，然后注入 drop_rate:100"
sim.jsonl     —— 模拟器真相："我收到了 write(40001)=42；我回了 nil"
xboard.jsonl  —— SUT 行为：四路通道在 t=... 秒对外报的 (rid, value, quality)
```

`asserter verify` 把三者在时间轴上对齐，给出 L1/L2/L3/L4/L5/L6 判决。**任一 layer 不符**都会落到 `junit.xml / summary.json / timeline.html`。这就是 MVP 方案里 A 类、B 类用例"读到预期值"、"恢复自动清除"等口头判据的机读实现。

---

## 1. 环境准备

### 1.1 工具链

| 工具 | 版本 | 用途 |
|------|------|------|
| Go | ≥ 1.25.3 | 构建 simctl / asserter / framework / testcases；运行 `go test` |
| bash | ≥ 4 | `run.sh` 编排脚本（Linux/macOS）；Windows 建议用 WSL |
| curl / jq | 常用版本即可 | 手动敲 simctl 控制面、调试 |
| xboard 主程序 | 当前分支 CMake 构建产物 | 被测 SUT，必须能加载 xlsx 点表、输出到 HTTP/MQTT/NATS |
| MQTT broker | 任何一个 2.x mosquitto / emqx 均可 | `tcp://127.0.0.1:1883` 默认 |
| NATS server | ≥ 2.10 | `nats://127.0.0.1:4222` 默认 |

### 1.2 一次性构建

```bash
# simctl
cd e2e/simulators
go build -o bin/simctl ./cmd/simctl

# asserter
cd ../asserter
go build -o bin/asserter ./cmd/asserter

# pointtable2xlsx（下文统一用别名 ptx）
cd ../tools/pointtable2xlsx
go build -o ptx ./cmd/pointtable2xlsx     # Linux/macOS
# PowerShell: go build -o ptx.exe .\cmd\pointtable2xlsx

# 测试框架 + MVP 用例（会自动 go.sum）
cd ../../testcases/framework     && go test ./... -count=1
cd ../modbus-basic               && go test ./... -count=1   # 无 XBOARD_E2E=1 时会 SKIP
```

> **全绿要求**：以上 `go build` / `go test` 必须全部返回 0，否则后续步骤无意义。
> 这也是 PR 门禁"编译是否通过"的最小判据。

### 1.3 启动依赖服务（按用例需要）

```bash
# MQTT
docker run -d --name e2e-mqtt -p 1883:1883 eclipse-mosquitto:2
# NATS
docker run -d --name e2e-nats -p 4222:4222 nats:2.10
```

xboard 主程序的启动留给项目既有 CMake / 启动脚本，**本文档只约定它最终要暴露的
端点**（见 §4.3）。

---

## 2. 五步闭环（端到端流程）

任何一条新 E2E 用例都按这五步走。下文每一步给出命令 + 产物 + 判据。

### 步骤 1 · 写点表 JSON，过 `ptx validate`

**目标**：把"这个用例有哪些点位，初值、jitter、读写属性是什么"一次性描述清楚。

```bash
# 挑一份现有示例改造 / 新写一份
cp e2e/point-tables/examples/01-modbus-write-and-cmd.json \
   e2e/point-tables/examples/20-modbus-basic-smoke.json

# 改：meta.caseID、board.boardType（必须全局唯一，10 槽 LRU 限制）、
#     sheets.read[].sim.value / jitter、modbus.funcCode/register

# 语法 + xboard 语义双校验；ERROR 阻断 CI，WARN 放行
e2e/tools/pointtable2xlsx/ptx validate -in e2e/point-tables/examples/20-modbus-basic-smoke.json
```

**产出**：就一个 JSON 文件，commit 到仓库即可。

**常见坑**（更多见 [`点表-json-schema.md`](点表-json-schema.md)）：
- `id` 不连续 / 首列空 → xboard 静默截断整表，`ptx validate` 会直接 ERROR。
- `board.boardType` 复用旧用例 → 命中 `TemplateManager` 的 10 槽 LRU，旧值悄悄复活。
- `isShow: false` → xboard 静默丢弃该点，`ptx validate` 会降 WARN 提示。

### 步骤 2 · `ptx generate` 产出双产物

**目标**：从一份 JSON 同时产出 xboard 要的 `xlsx` 和 simctl 要的 `.sim.json`，
保证两端完全同源。

```bash
e2e/tools/pointtable2xlsx/ptx generate \
  -in  e2e/point-tables/examples/20-modbus-basic-smoke.json \
  -out e2e/point-tables/generated/
```

**产出**（目录 `e2e/point-tables/generated/`，默认 `.gitignore`，当 CI artifact）：

```
e2e.modbus.basic-smoke.xlsx           ← xboard LoadFromExcel 吃
MVP-MODBUS-BASIC.sim.json             ← simctl --points 吃
manifest.json                         ← 回链 caseID ↔ 生成文件，CI artifact
```

**判据**：
- xlsx 里每一行 read/write 点都能在 `.sim.json` 里按协议规则找到对应 address；
  两者同源，发现不一致 = 生成器 bug（tracking issue 到 `tools/pointtable2xlsx`）。
- `.sim.json` 顶层 `scanIntervalMs` 必须是**正数**（来自 `baseInfo.limit_interval`），
  否则 asserter 的收敛窗会退化为 `max(0, 3s) = 3s`，故障恢复场景大概率误判。

### 步骤 3 · 启动 simctl，得到 `sim.jsonl`

**目标**：把 `.sim.json` 喂给对应协议插件，让 SUT 有"设备"可采；同时让 simctl
把收到的请求、回的响应都埋点到 `sim.jsonl`。

```bash
# 以 modbus 为例：TCP :1502，控制面 :7600，trace 写到 work/sim.jsonl
mkdir -p work
e2e/simulators/bin/simctl modbus \
  --config-file e2e/simulators/configs/modbus.yaml \
  --points e2e/point-tables/generated/MVP-MODBUS-BASIC.sim.json \
  --ctrl-addr 127.0.0.1:7600 \
  --trace-out work/sim.jsonl \
  > work/simctl.log 2>&1 &

# 等待就绪
until curl -sf http://127.0.0.1:7600/v1/health >/dev/null; do sleep 0.2; done
```

**产出**：
- TCP :1502 上的 Modbus 服务端。
- HTTP :7600 上的控制面 (`/v1/points`、`/v1/inject`、`/v1/inject/revert`、
  `/v1/shutdown`，全列表见 `simulators/internal/control/server.go`)。
- 不断追加的 `work/sim.jsonl`（每次 read / write / inject / revert 都一条）。

**验证**：
```bash
curl -s http://127.0.0.1:7600/v1/status | jq '.pointCount, .fault'
# 点数应等于 .sim.json 里 points 的条数，fault 应为 {}（空）
```

### 步骤 4 · 启动 SUT（xboard）+ `asserter start`

**目标**：让 xboard 指向 simctl 暴露的协议端点、MQTT、NATS，同时让 asserter
抓它的四路输出到 `xboard.jsonl`。

**先启 SUT**（沿用项目既有启动脚本，关键配置项如下）：

| 配置 | 期望值 |
|------|--------|
| 点表路径 | 步骤 2 产出的 `<boardType>.xlsx` |
| Modbus 目标 | `127.0.0.1:1502` |
| MQTT broker | `tcp://127.0.0.1:1883`，topic 默认 `xlink/v1/+/bizmod.UpSide/PushValue` |
| NATS server | `nats://127.0.0.1:4222`，subject 默认 `xboard` |
| HTTP ApiApp | `127.0.0.1:8990`（`/value`、`/collect/value`） |
| 其它 | 按 `configs/default-zero-disk.yaml` 保持"零落盘"前提（F 类约束） |

**再启 asserter**：

```bash
e2e/asserter/bin/asserter start \
  --case modbus-basic \
  --trace-out work/xboard.jsonl \
  --http-base  http://127.0.0.1:8990 \
  --http-rid   VOLT_A  --http-rid VOLT_B  --http-rid CURRENT \
  --mqtt-url   tcp://127.0.0.1:1883 \
  --nats-url   nats://127.0.0.1:4222 \
  > work/asserter.log 2>&1 &
```

**判据**：
- `work/xboard.jsonl` 文件在 `scanInterval` 的两三倍时间内开始出现新行。
- 四条通道至少各有一条 event（表示 collector 和 SUT 都连通）。
- 如果只看到 `http-value` 但没有 `mqtt` 条目 → 先排查 broker 和 topic 匹配，
  不要急着怀疑 xboard。

### 步骤 5 · Go 测试脚本驱动场景 + `asserter verify`

**目标**：用测试 DSL 把"要让 SUT 经历什么"记成 `intent.jsonl`，同时通过
simctl 控制面真正改变模拟器状态；跑完收尾时自动触发对账。

`testcases/modbus-basic/case_test.go` 是参考实现，关键 API：

```go
c := harness.Start(t, harness.Options{
    CaseID:      "modbus-basic",
    SimctlURL:   "http://127.0.0.1:7600",
    WorkDir:     workDir,        // intent.jsonl 落地在这里
    SimTrace:    "work/sim.jsonl",
    XboardTrace: "work/xboard.jsonl",
    SimDoc:      "e2e/point-tables/generated/MVP-MODBUS-BASIC.sim.json",
    AsserterBin: "e2e/asserter/bin/asserter",
    Layers:      []string{"L1", "L2", "L4", "L5"},   // CI 默认
    Mode:        "ci",
})

ctx := context.Background()
c.Expect(ridVoltA, 220.0)                                      // 宣言稳态期望
c.Wait("cold boot", convergenceWait())                          // 跨收敛窗
c.SetValue(ctx, ridVoltA, "0x03/40001", 230.0)                  // 改值
c.Wait("push settle", convergenceWait())
c.InjectFault(ctx, ridVoltA, map[string]any{"drop_rate": 100})  // 故障
c.Wait("hold fault", 5*time.Second)
c.RevertFault(ctx, ridVoltA)                                    // 恢复
c.Wait("post-fault convergence", convergenceWait())
// c.End() 已注册在 t.Cleanup，自动触发 asserter verify
```

**verify 产物**（默认写在 `<WorkDir>/reports/<caseID>/`）：

```
junit.xml       每个 finding = 一条 testcase；CI 直接用 mikepenz/action-junit-report
summary.json    { case, mode, passed, counters, findings[] }，机器可读
timeline.html   浏览器打开，三条泳道（intent / sim / xboard）对齐时间轴
```

**判据**：`go test` 的退出码 == `verify` 的退出码。`0` = 通过；非 0 =
至少一个 SevError 级 finding。

### 步骤 5 的对账规则（六层金字塔）

| 层 | 检查 | CI 阻塞 | Nightly 阻塞 |
|----|------|---------|--------------|
| **L1 可达性** | 每个 intent 声明的 `(rid, value)` 在每条启用通道的稳态窗内至少出现一次 | 是 | 是 |
| **L2 功能等价** | 稳态窗内 xboard 每帧值 == oracle（`sim.newValue` > `intent.set-value`），相对容差 1e-4 | 是 | 是 |
| **L3 质量契约** | 稳态期 `quality=Good / status=Normal`；故障期 `quality≠Good`（防缓存伪造新鲜） | warn | 是 |
| **L4 时序单调** | 每条 `(rid, channel)` 的 `xbTsMs` 非递减 | 是 | 是 |
| **L5 跨通道一致** | 稳态窗 + 允许 skew 内，四条通道同 rid 值一致 | 是 | 是 |
| **L6 统计鲁棒性** | 毛刺率、冷启收敛延迟、故障恢复 P99 | 跳过 | 是 |

**稳态窗定义**：`max(2 × scanInterval, 3s) + north_push_interval`。
case 开始、故障注入起止的左右窗口都被判为瞬态，不计入 L1/L2/L3/L5。

---

## 3. 最小端到端示例：modbus-basic

本章是把 §2 具体落到 `testcases/modbus-basic`，开箱即跑。

### 3.1 目录结构

```
e2e/testcases/modbus-basic/
├── modbus-basic.sim.json        ← 简化版手写 .sim.json（下一步接 ptx 产物）
├── case_test.go                 ← Go 测试脚本（冷启→set→fault→revert→set）
├── run.sh                       ← 编排 simctl+asserter[+xboard]，跑 go test
└── README.md                    ← 本用例的使用说明（本文档的子集）
```

> 当前 `modbus-basic.sim.json` 是 `asserter` 单独 smoke 的最小 seed。
> **Plus 阶段**应把它替换成"从 `examples/20-modbus-basic-smoke.json` 经
> `ptx generate` 产出的 MVP-MODBUS-BASIC.sim.json"，保证 xboard xlsx 与
> simctl .sim.json 同源。

### 3.2 跑通步骤（Linux/WSL）

```bash
# 0) 依赖服务
docker run -d --name e2e-mqtt -p 1883:1883 eclipse-mosquitto:2
docker run -d --name e2e-nats -p 4222:4222 nats:2.10

# 1) 构建一次性产物（见 §1.2）

# 2) 启动 xboard（项目已有启动方式）指向 127.0.0.1:1502（modbus）
#    MQTT 1883 / NATS 4222 / HTTP 8990。留待 CMake 产物。

# 3) 跑本用例
export XBOARD_E2E=1      # 关键：否则 go test 直接 SKIP
cd e2e/testcases/modbus-basic
./run.sh
```

`run.sh` 内部做的事（简写，实际脚本见文件）：

1. 启 `simctl modbus --points modbus-basic.sim.json --ctrl-addr :7600 --trace-out work/sim.jsonl`
2. 启 `asserter start --trace-out work/xboard.jsonl --http-base ... --mqtt-url ... --nats-url ...`
3. （可选）启 `$XBOARD_CMD` 作为 xboard sidecar
4. `go test -v ./...`，测试结束时 `t.Cleanup` 里的 `c.End()` → `asserter verify`
5. `trap 'kill ...'` 收尾

### 3.3 Windows 现状

目前只有 `run.sh`；Windows 下需要手动启动三个 sidecar，然后：

```powershell
$env:XBOARD_E2E = "1"
$env:SIMCTL_URL = "http://127.0.0.1:7600"
$env:SIM_TRACE = "work\sim.jsonl"
$env:XBOARD_TRACE = "work\xboard.jsonl"
$env:SIM_DOC = ".\modbus-basic.sim.json"
$env:ASSERTER_DIR = "..\..\asserter"
go test -v ./...
```

---

## 4. 接入新用例 / 新协议的 9 步手册

当 MVP 首批跑通后，扩展到新的协议 / 新的场景，把下面 9 步按顺序抄一遍。

### 4.1 写点表 JSON

1. **从现有示例 fork**：`cp e2e/point-tables/examples/<类似>.json 20-xxx.json`。
2. **改** `meta.caseID`（对齐 MVP 用例 ID，如 `MVP-A-05-SNMP-BASIC`）。
3. **改** `board.boardType` 确保全局唯一（避免 `TemplateManager` 10 槽 LRU 命中老数据）。
4. **`ptx validate`** 过掉 ERROR。

### 4.2 生成双产物

5. `ptx generate -in 20-xxx.json -out e2e/point-tables/generated/`。

### 4.3 新建 testcase 目录

6. 从 `modbus-basic` fork：
   ```bash
   cp -r e2e/testcases/modbus-basic e2e/testcases/<case>
   ```
7. 改 `go.mod` 的 module 名 + `go.mod replace` 保持正确。
8. 改 `case_test.go`：
   - RID 和地址对齐新点表（`0x03/40001` → 新协议的 address 格式）；
   - `Expect / SetValue / InjectFault` 按场景需要调整；
   - 如果是故障注入系列（MVP-B-Fxx / Jxx），参考 `simctl` 的 fault spec：
     `{"drop_rate":100}` / `{"delay_ms":500,"jitter_ms":200}` /
     `{"hang":true}` / `{"crash_in_ms":500}`。

### 4.4 接入 CI

9. 在 `run.sh` / Makefile / GitHub Actions 矩阵里把 `<case>` 加进去。
   模板见 [`asserter/docs/ci.md`](asserter/docs/ci.md)。

---

## 5. CI 接入规约

完整片段见 [`asserter/docs/ci.md`](asserter/docs/ci.md)。关键决策：

| 频率 | Mode | Layer | 阻塞条件 | 对应 MVP 用例集 |
|------|------|-------|----------|-----------------|
| 每次 PR | `ci` | L1/L2/L4/L5 | SevError 阻塞合并 | MVP-A 全部 + B.F01/F04/J01/R01 + C-01/02 + D-01 + F-04 |
| 主干合入 | `ci` | L1/L2/L4/L5 | SevError 阻塞打包 | 上一行 + B 全部 + C 全部 + D 全部 + F-01 |
| 每日夜测 | `nightly` | L1-L6 | 仅 SevFatal 阻塞；SevError/Warn → 飞书告警 | 上一行 + F-02/F-03 + 规模化 + 长稳 1h |

**门禁硬规则**（不可 override）：
- 任何用例产生 core / cgroup OOM / 检测到线程静默消失 → 自动阻断。
- `asserter verify` 非零退出 → 自动阻断合并。
- L4 时序断言发现 `xbTsMs` 回退 → 自动阻断（数据丢失或时钟跳变，不能放行）。

---

## 6. 故障排查清单

按"找不到"现象对号入座，节省时间。

| 症状 | 最常见原因 | 检查方法 |
|------|-----------|----------|
| `asserter verify` 报 **L1 missing**：某 rid 在某通道没出现 | SUT 没把那个 rid 推到该通道 / topic 不匹配 / collector 启动慢 | `jq '.channel' work/xboard.jsonl | sort -u` 看通道齐不齐；`tail work/xboard.jsonl` 看 rid |
| `asserter verify` 报 **L2 mismatch**：值不对 | 点表 `transform` 换算没算 / simctl jitter 过大 / xboard 缓存没 flush | 对比 `sim.jsonl`（`returnedValue`） vs `xboard.jsonl`（`value`），再看 `intent.jsonl` 的 `expect` 值 |
| `asserter verify` 报 **L4 ordering**：`xbTsMs` 回退 | xboard 多个采集 worker 对同一 rid 写入没排序 / NTP 跳变 | 抓住 finding 里的 `ts` 邻近两帧，看 `xbTsMs` 差值和系统 NTP 日志 |
| **L5 parity** 长期在 `skew=2s` 内报错 | 通道间 push 间隔差太大 / 某通道发生重连 | 用 `timeline.html` 看相同 rid 在不同通道的时间偏移 |
| `simctl` 启动后 `/v1/points` 返回空 | `.sim.json` 路径错 / `schemaVersion` 不匹配 / JSON 语法错 | `curl -s :7600/v1/status`，然后看 simctl.log 首 20 行 |
| `asserter start` 报 `no collectors configured` | 四条通道 flag 全没传 | 至少传一个 `--http-base/--mqtt-url/--nats-url` |
| `go test` 一直 SKIP | 忘了 `export XBOARD_E2E=1` | `env | grep XBOARD` |
| xboard 启动后 `xboard.jsonl` 一行都没有 | HTTP ApiApp 没启动 / MQTT 订阅 topic 不对 / NATS subject 不对 | 手动 `curl http://localhost:8990/value?rid=...`；`mosquitto_sub -t '#' -v` 看 broker 里有没有 |

---

## 7. 已知限制与 Plus 版扩展

### 7.1 MVP 已闭环部分

- 点表 JSON → xlsx + sim.json 双产物（Modbus / SNMP / LECS / Santak / Universe 生成面）。
- simctl 的 Modbus/SNMP/Santak/LECS 四插件 + HTTP 控制面 + `sim.jsonl` trace。
- asserter 四通道 collector + L1-L6 对账 + JUnit/summary/timeline 产物。
- testcases/framework DSL + 单 MVP 用例 `modbus-basic`。

### 7.2 尚未收敛的缺口（进 Plus 版）

| 缺口 | 影响 | Tracking |
|------|------|----------|
| `modbus-basic` 的 `.sim.json` 没走 `ptx generate`，而是手写 seed | 不体现"一源双产物"的完整链路 | 替换成 `examples/20-*.json` + ptx 产出 |
| MQTT collector 默认 JSON payload；xboard 线上是 Protobuf | MQTT 通道的 value 字段需要后端 Protobuf 解码 | `asserter/internal/collector/mqtt.go` 已标 TODO |
| `asserter stop` 占位 | 目前靠 `kill`；pidfile 不可靠 | 需要补 pidfile 读写 |
| Windows `run.ps1` 缺失 | Windows 下只能手工启动三 sidecar | 优先级随现场是否有 Windows 机器而定 |
| B 类真故障 SLA 硬值 | 当前 `<SLA_FAULT_SEC>` 为占位 | 首轮夜测出数据后回填 |
| Universe / Drivers ABI 兼容样本 | 见 `E2E-前置资产清单.md §4/§5`，目前只有 L1 最小样本 | L2/L3/L4 按客户清单补 |
| F 类 eMMC 寿命 72h 长稳 | MVP 只验 1h 稳态 | 进 Plus (`§3.16 WEAR-05`) |

### 7.3 扩展优先级建议

1. **把 modbus-basic 的 `.sim.json` 切换为 ptx 产物** —— 证实"一源双产物"契约。
2. **落地 MVP-B-F04 (half-open) 用例** —— 直接对齐 `drivers/modbus/代码分析2.md` 的故障定向回归。
3. **补 MVP-A 全 10 条用例** —— 每驱动一正一反；反例点表命名见 `E2E-前置资产清单.md §3.4`。
4. **E 类进程级基线采集接入** —— 在 `run.sh` 前后跑 `observers/proc-snapshot.sh`，
   结果作为 asserter `summary.json` 的 `sidecar` 字段一起归档（暂无原生集成，
   先放在 JUnit 的 system-out 里兜底）。
5. **MQTT Protobuf 解码落地** —— 把线上 `.proto` 编进 asserter，打开真实通道断言。
6. **Nightly 模式开 L3/L6** —— 先收集两周 baseline，再用 L6 的 `glitchRate` 回归合入门禁。

---

## 8. 版本与变更记录

| 版本 | 日期 | 变更 |
|------|------|------|
| v0.1 | 2026-04-20 | 首版。覆盖点表→simctl→asserter→testcases 的 MVP 闭环；Plus 扩展项明确落盘 |

**维护原则**：本文档只进不出。每新增一步必须同时给出 ① 命令 ② 产物
③ 验证方法；留空项一律打 `TODO:` 并写清阻塞方，避免"说了没人做"。

> 有问题或补充，请在 `e2e/` 目录下 PR 并在 commit message 里反链
> `E2E-MVP落地执行说明书.md`。
