---
name: e2e simulators go framework
overview: 在 `e2e/simulators/` 建立一个 Go 主体 + 编译期静态插件的模拟器框架，覆盖 Modbus TCP/RTU、SNMP、Santak UPS、LECS 五个核心协议，并提供统一的 `.sim.json` 数据源、故障注入控制面与 `run.sh` 入口，满足 [e2e/E2E-前置资产清单.md](e2e/E2E-前置资产清单.md) §2 全部 Must 项。
todos:
  - id: go-module
    content: 初始化 e2e/simulators go module + 目录骨架 + cobra CLI 入口 + plugin 注册机制 + slog 日志
    status: completed
  - id: core-pointstore
    content: 实现 pointstore：消费 pointtable2xlsx 的 .sim.json，线程安全 Get/Set，Reload 支持
    status: completed
  - id: core-fault
    content: 实现 fault.Profile + Guard 中间件（delay/jitter/errorRate/hang/malform/crash），含概率与时序的单测
    status: completed
  - id: core-control
    content: 实现 HTTP 控制面 chi 路由：/v1/health /status /inject /points /shutdown，附 httptest 覆盖
    status: completed
  - id: plugin-modbus
    content: modbus 插件：基于 tbrandon/mbserver 包装 TCP + RTU；实现 0x01-0x04 读 + 0x05/06/0F/10 写；异常码注入 + 拔线模拟；simonvetter/modbus client 做回环测
    status: completed
  - id: plugin-snmp
    content: snmp 插件：基于 slayercat/GoSNMPServer 实现 v2c agent；OID 绑定 pointstore；POST /v1/snmp/trap 发 Trap；gosnmp client 做回环测
    status: completed
  - id: plugin-santak
    content: santak 插件：自研 ASCII UPS server（TCP + serial）；Q1/F 命令模板渲染；故障字位注入；golden-file 测试对齐 xboard 抓包
    status: completed
  - id: plugin-lecs
    content: lecs 插件：自研 0x7E/0x0D ASCII-hex framing；复刻 drivers/lecs/protocol/lecs_packet.cpp 的 checksum/LecsLen；畸形帧注入；golden-file 测试
    status: completed
  - id: run-sh
    content: scripts/run.sh：start/stop/inject-fault/get-status 幂等实现；PID 管理；curl 到控制面；--revert 支持；给 5 个协议各写一份 configs/*.yaml 默认配置
    status: completed
  - id: docs
    content: 写 e2e/simulators/README.md：协议库选型说明、快速上手、fault 速查表、run.sh 契约、与 pointtable2xlsx 的集成示例、CI 片段、已知限制（Windows 不跑 RTU）
    status: completed
isProject: false
---

## 目标范围

覆盖 [e2e/E2E-前置资产清单.md](e2e/E2E-前置资产清单.md) §2.1 / §2.2 / §2.3 的全部 Must 项：

- 5 个协议插件：`modbus`（TCP + RTU 合并）、`snmp`（v1/v2c，Trap 可选）、`santak`（ASCII UPS）、`lecs`（0x7E ASCII-hex 封装）
- 统一故障注入 API：crash / hang / 畸形帧 / 错误率 / 延迟 / 点值在线修改
- 统一 `run.sh start|stop|inject-fault|get-status` 入口
- 消费上游 `pointtable2xlsx` 产出的 `.sim.json`（地址格式已对齐，见 [e2e/tools/pointtable2xlsx/internal/sim/emit.go](e2e/tools/pointtable2xlsx/internal/sim/emit.go) L94-127）
- MQTT broker、NATS 本次不做（后续另起任务）
- RTU 只做 Linux socat pty 模式，Windows 不跑

## 技术选型

- Modbus TCP + RTU server：[tbrandon/mbserver](https://github.com/tbrandon/mbserver)（唯一同时覆盖 TCP + 串口的 Go slave 库）
- SNMP agent：[slayercat/GoSNMPServer](https://github.com/slayercat/GoSNMPServer)（v2c/v3 + Trap）
- Santak / LECS：自研（各 ~200-250 行，协议简单，xboard 侧在 [drivers/santak/protocol/santak_packet.cpp](drivers/santak/protocol/santak_packet.cpp) / [drivers/lecs/protocol/lecs_packet.cpp](drivers/lecs/protocol/lecs_packet.cpp) 已有参考实现）
- CLI：`github.com/spf13/cobra`；HTTP：`net/http` + `github.com/go-chi/chi/v5`
- 日志：stdlib `log/slog`（INFO/DEBUG 分级，stdout）
- 配置：`gopkg.in/yaml.v3`
- 串口：`go.bug.st/serial`
- 测试：`github.com/stretchr/testify` + 客户端用 `github.com/simonvetter/modbus` / `github.com/gosnmp/gosnmp` 做回环

## 代码结构

```
e2e/simulators/
├── go.mod
├── go.sum
├── README.md
├── cmd/simctl/
│   └── main.go                    # cobra 入口，扫描 plugin 注册表生成子命令
├── internal/
│   ├── plugin/
│   │   └── registry.go            # Plugin 接口 + Register/ForEach
│   ├── pointstore/
│   │   ├── store.go               # 线程安全 map[addr]Value + Subscribe channel
│   │   └── simjson.go             # 加载/热重载 pointtable2xlsx 的 .sim.json
│   ├── fault/
│   │   ├── profile.go             # atomic 字段的 FaultProfile
│   │   └── guard.go               # Guard(ctx) 中间件：应用 delay/errorRate/hang/crash
│   ├── control/
│   │   ├── server.go              # chi router + 全部 /v1/* 端点
│   │   └── handlers.go            # health/status/inject/points/shutdown
│   ├── telemetry/
│   │   └── logger.go              # slog + JSON handler
│   └── serverutil/
│       └── lifecycle.go           # ctx/signal/listener 公共 helper
├── plugins/
│   ├── modbus/
│   │   ├── plugin.go              # 注册 init()
│   │   ├── server.go              # tbrandon/mbserver 包装 + TCP/RTU 两种监听
│   │   ├── handlers.go            # 0x01-0x04 读 + 0x05/06/0F/10 写，含 fault guard
│   │   └── server_test.go         # 用 simonvetter/modbus client 回环
│   ├── snmp/
│   │   ├── plugin.go
│   │   ├── agent.go               # slayercat/GoSNMPServer + OID 绑定
│   │   ├── trap.go                # POST /v1/snmp/trap 发 trap
│   │   └── agent_test.go
│   ├── santak/
│   │   ├── plugin.go
│   │   ├── server.go              # TCP 监听 or serial，ReadUntil('\r')
│   │   ├── command.go             # Q1/Q/F 等命令 → header+body+tail 模板
│   │   └── server_test.go
│   └── lecs/
│       ├── plugin.go
│       ├── server.go              # 0x7E...0x0D framing
│       ├── codec.go               # ASCII-hex 编解码 + 4 字节 checksum
│       └── codec_test.go
├── configs/
│   ├── modbus-tcp.yaml            # :502 / slave 1 / 寄存器区大小
│   ├── modbus-rtu.yaml            # --serial /dev/pts/3
│   ├── snmp.yaml                  # :161 / community public
│   ├── santak.yaml                # :2500
│   └── lecs.yaml                  # :7000 / ver=0x20 / addr=0x01
├── scripts/
│   └── run.sh                     # §2.3 规定的统一入口
└── examples/
    └── sim-from-pointtable.md     # 如何把 pointtable2xlsx 产物喂给 simctl
```

## 核心抽象

### Plugin 接口 ([internal/plugin/registry.go](e2e/simulators/internal/plugin/registry.go))

```go
type Runtime struct {
    Points  *pointstore.Store
    Fault   *fault.Profile
    Logger  *slog.Logger
    Control *control.Server        // 可在此挂协议专属端点
}

type Plugin interface {
    Name() string                  // "modbus" | "snmp" | ...
    BindFlags(cmd *cobra.Command)  // 注册 --serial / --port / --slave 等
    Start(ctx context.Context, rt Runtime) error  // 阻塞至 ctx 取消
}

func Register(p Plugin)
func ForEach(fn func(Plugin))
```

每个插件包在 `init()` 里 `plugin.Register(&mbPlugin{})`。`cmd/simctl/main.go` 遍历注册表把每个 Plugin 挂成一个 cobra 子命令：

```
simctl modbus --port 502 --config cfg.yaml --points board.sim.json --ctrl-port 8080
simctl snmp   --port 161 --config cfg.yaml --points board.sim.json --ctrl-port 8081
...
```

### Fault Profile ([internal/fault/profile.go](e2e/simulators/internal/fault/profile.go))

```go
type Profile struct {
    delayMS     atomic.Int64   // 基础延迟
    jitterMS    atomic.Int64   // 抖动上限
    errorRate   atomic.Uint64  // 0..10000 (basis points)
    hang        atomic.Bool
    malformRate atomic.Uint64
    crashAt     atomic.Int64   // unix ns; 0 = never
}

func (p *Profile) Guard(ctx context.Context) GuardDecision // {drop/malform/delay/proceed}
```

协议 handler 在产生回包前先 `p.Guard(ctx)`：`drop` 直接 return（hang 效果）；`malform` 返回 plugin 提供的畸形帧；`delay` 睡一会再正常回。crash 由后台 goroutine 到时 `os.Exit(1)`。

### pointstore ([internal/pointstore/store.go](e2e/simulators/internal/pointstore/store.go))

```go
type Store struct { /* sync.RWMutex + map[string]Point */ }
func LoadSimJSON(path string) (*Store, error)  // 消费 emit.go 的 sim.Doc
func (s *Store) Get(addr string) (Point, bool)
func (s *Store) Set(addr string, value any)    // HTTP /v1/points PUT
func (s *Store) Reload(path string) error      // HTTP /v1/points/reload
```

`Point.Address` 已由 [emit.go L94-127](e2e/tools/pointtable2xlsx/internal/sim/emit.go) 按协议约定好（`0x03/40001` / OID / `CID1/CID2/cmdInfo` / `CMD/TestPointCode`），各插件内部按 addr 规则再拆一次。

### 控制面 REST ([internal/control/handlers.go](e2e/simulators/internal/control/handlers.go))

```
GET  /v1/health              200 {"ok":true,"plugin":"modbus"}
GET  /v1/status              {fault,pointCount,uptime,conns}
POST /v1/inject              {delay_ms,jitter_ms,error_rate,hang,malform_rate,crash_in_ms}
POST /v1/inject/revert
GET  /v1/points              全量快照
GET  /v1/points/{addr}
PUT  /v1/points/{addr}       {"value":123.45}
POST /v1/points/reload       从磁盘重读 .sim.json
POST /v1/shutdown            graceful
```

## 每协议插件要点

### modbus（TCP + RTU 共享一个插件）

- `tbrandon/mbserver`：`srv.RegisterFunctionHandler(0x03, handleReadHolding)`
- 地址解析：`.sim.json` 的 addr 形如 `0x03/40001`，按功能码分桶
- 异常码注入：根据 fault.Profile 的 errorRate 返回 `0x01 IllegalFunction`/`0x02 IllegalDataAddress`/`0x03 IllegalDataValue`/`0x04 SlaveDeviceFailure`，轮转或配置决定
- RTU：`srv.ListenRTU(&serial.Config{Address: "/dev/pts/3", BaudRate: 9600, ...})`
- 拔 TCP：收到 inject 指令后 `srv.Close()` 再 listen（等价拔线）
- 超长帧 / 分包：Should 能力，用自定义 `net.Conn` 包装层在写出前切包、填 padding

### snmp

- `slayercat/GoSNMPServer`：`master := NewMasterAgent(); master.SubAgents = [...]`
- OID 由 `.sim.json.address` 直接提供
- v2c community + v3 user（若产品承诺）
- 畸形响应：通过自定义 `OIDValueGetFunc` 在需要时返回 `gosnmp.NoSuchObject` 或 `WrongType`
- Trap：`POST /v1/snmp/trap` 带 `{oid,value,varbinds}` → `master.SendTrap(...)`

### santak（自研）

- TCP 监听 `:2500`（默认）或 serial
- 每连接：`bufio.Reader.ReadBytes('\r')` 循环；查 `config.Commands[cmdID]`，拼 `header + body + tail`
- body 模板支持从 pointstore 取值：`"(<%=voltage%> <%=current%> <%=status%>\r"`，用 `text/template` 渲染
- 故障模式支持：市电失（status bit 0=1）、电池告警（bit 1=1）、过温（bit 3=1）、畸形状态字（直接改 body 字节）

### lecs（自研）

- TCP 监听 `:7000` 或 serial
- 按 `0x7E` 找帧头、`0x0D` 找帧尾；内部 ASCII-hex → bytes
- 校验：实现 xboard 侧 [drivers/lecs/protocol/lecs_packet.cpp](drivers/lecs/protocol/lecs_packet.cpp) L134-145 的 `LecsLen` + `checksum`（与请求一致）
- 按 `cid1/cid2/cmdInfo` 查表→组回包（addr 回填、RTN=0、13 字节 header + data + 4 字节 checksum + 0x0D）
- 畸形帧注入：改校验和、改 RTN、缩短 tail

## run.sh 契约 ([scripts/run.sh](e2e/simulators/scripts/run.sh))

```bash
# Usage:
#   run.sh start   <proto> [-c cfg.yaml] [-p board.sim.json] [-s /dev/pts/3]
#   run.sh stop    <proto>
#   run.sh inject-fault <proto> --delay 100 --jitter 50 --error-rate 0.3 --hang
#   run.sh inject-fault <proto> --revert
#   run.sh get-status   <proto>
```

- PID 文件：`/tmp/simctl-<proto>.pid`
- 控制端口：从 `configs/<proto>.yaml` 的 `ctrlPort` 字段读；脚本缓存到 `/tmp/simctl-<proto>.ctrl`
- inject-fault / get-status 全部走 `curl` 到 HTTP 控制面；脚本不做 docker exec
- 幂等：`start` 先 `stop`；`inject-fault` 每次覆盖整份 FaultProfile（符合 §6.4）
- `--revert` 等价 `POST /v1/inject/revert`

## 消费 pointtable2xlsx 产物

端到端示例（在 [examples/sim-from-pointtable.md](e2e/simulators/examples/sim-from-pointtable.md) 落文档）：

```bash
# 1. 从 JSON 生成 board_type.xlsx + .sim.json
./pointtable2xlsx generate -i e2e/point-tables/examples/01-modbus-write-and-cmd.json \
                           -o out/2_3_1_1_1_16_6.xlsx \
                           --sim out/2_3_1_1_1_16_6.sim.json

# 2. 启动模拟器
./e2e/simulators/scripts/run.sh start modbus \
    -c e2e/simulators/configs/modbus-tcp.yaml \
    -p out/2_3_1_1_1_16_6.sim.json
# 3. 注入故障
./e2e/simulators/scripts/run.sh inject-fault modbus --delay 200 --error-rate 0.3
# 4. 停止
./e2e/simulators/scripts/run.sh stop modbus
```

## 测试策略

- **单测**：`fault.Profile` 概率/延迟数学、`pointstore` 并发 Get/Set、LECS/Santak 编解码全量位比对（用 xboard C++ 侧抓包作为黄金样本）
- **插件回环集成测**：每个插件 `server_test.go` 在 goroutine 起 server、用对应客户端库（simonvetter/modbus / gosnmp）做 read/write，验证正常路径 + 注入后 fault profile 生效
- **Linux-only 集成测**：modbus-rtu 的 `TestRTURoundtrip` 用 `t.Skip()` 跳过 Windows（检查 `runtime.GOOS != "linux"`）
- **控制面契约测**：`internal/control/handlers_test.go` 用 `httptest.Server`
- 所有测试在 `go test ./...` 内完成，不依赖外部 docker / socat（通过 in-memory 管道或 loopback）

## 实施顺序与收敛点

每步都以 `go test ./... && go build ./cmd/simctl` 通过为收敛；每步末更新对应 README 片段。

## 关键风险与对策

- **tbrandon/mbserver 2024-07 未更新**：API 较稳定，如遇 bug 直接 fork 到 `e2e/simulators/third_party/` 打补丁；替代库 simonvetter/modbus server 不支持 RTU 是硬伤
- **slayercat/GoSNMPServer v3 权限修复近**：锁版本 `v0.5.2` 最新 stable
- **Santak / LECS 位精确回包**：用 xboard C++ 侧产出的黄金帧做 golden file 测试，不靠"看起来对"
- **运行时内存 50MB 约束**：二进制静态编译后基础 ~20MB，pointstore 按地址表大小线性，10k 点 <5MB；满足约束