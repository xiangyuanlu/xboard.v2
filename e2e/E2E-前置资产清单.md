# XBoard v2 E2E 前置资产清单

> **定位**：本文档列出 E2E 测试**开跑前必须准备齐的一切资产**——点表、模拟器、样本插件、旧驱动、故障注入 / 观测工具等。
>
> 本文不讨论"测什么 / 怎么判定"（见 `E2E-测试方案.md` 与 `E2E-MVP.md`），只回答"要准备什么、放在哪里、版本怎么管"。
>
> **受众**：SRE / 测试工程师 / 开发工程师——凡参与落地 E2E 环境的人。

---

## 0. 目录

- [1. 通用约定](#1-通用约定)
- [2. 协议模拟器](#2-协议模拟器)
- [3. 点表资产](#3-点表资产)
- [4. Universe 驱动兼容性样本](#4-universe-驱动兼容性样本)
- [5. Drivers ABI 兼容性样本（C++ 定制 `.so`）](#5-drivers-abi-兼容性样本c-定制-so)
- [6. 故障注入工具](#6-故障注入工具)
- [7. 观测与取证工具](#7-观测与取证工具)
- [8. 配置与镜像](#8-配置与镜像)
- [9. 资产版本化与维护](#9-资产版本化与维护)
- [10. 准备状态自检表](#10-准备状态自检表)

---

## 1. 通用约定

### 1.1 存放位置

所有 E2E 资产集中在仓库内 `e2e/` 下，子目录与本文档章节对齐：

```
e2e/
├── simulators/                       # § 2 ——单一 Go 二进制 simctl + 插件
│   ├── cmd/simctl/                   # CLI 入口（cobra）
│   ├── internal/                     # pointstore / fault / control-plane 公共核心
│   ├── plugins/                      # 按协议拆分，init() 注册
│   │   ├── modbus/                   # TCP + RTU（同一插件，--transport=tcp|rtu）
│   │   ├── snmp/                     # v1/v2c agent + Trap sender
│   │   ├── santak/                   # MEGA-tec UPS ASCII（TCP + serial）
│   │   └── lecs/                     # 0x7E/0x0D ASCII-hex（TCP + serial）
│   ├── modbus/run.sh                 # 统一入口脚本，按驱动一个目录
│   ├── snmp/run.sh
│   ├── santak/run.sh
│   ├── lecs/run.sh
│   ├── configs/*.yaml                # 各协议默认配置样例
│   ├── scripts/                      # common.sh / build.sh / gen-tls.sh
│   └── README.md                     # 库选型、快速上手、HTTP 控制面文档
├── tools/
│   └── pointtable2xlsx/              # § 3 ——JSON→xlsx+.sim.json 生成器（Go）
├── point-tables/                     # § 3 ——点表 JSON 源仓
│   ├── README.md                     # 使用指引、CI 片段
│   ├── schema/
│   │   └── point-table.schema.json   # 机读 Schema
│   ├── examples/*.json               # 5 个边界示例（01~05）
│   └── generated/                    # `ptx generate` 产物（.gitignore，CI artifact）
├── 点表-xlsx-最小规格.md              # xboard 消费侧 xlsx 契约
├── 点表-json-schema.md                # JSON 源 Schema 人类文档
├── universe-samples/    # § 4
│   ├── minimal/         # 最小回调样本
│   ├── customer-like/   # 客户定制代表
│   └── faulty/          # 异常样本
├── driver-so-samples/   # § 5
│   ├── old-headers/
│   ├── multi-toolchain/
│   └── symbol-conflict/
├── fault-injection/     # § 6
├── observers/           # § 7
├── configs/             # § 8
└── README.md            # 资产总览 + 维护负责人
```

### 1.2 命名规范

- 用例资产文件名**必须**能回链到用例 ID：
  - 点表 JSON 源：`NN-<protocol>-<feature>.json`（如 `01-modbus-write-and-cmd.json`），真正的 `caseID`（如 `MVP-A-01`）写在 JSON 的 `meta.caseID`
  - 生成物：`<boardType>.xlsx`（`.` → `_`）+ `<caseID>.sim.json`
  - 故障注入脚本：`MVP-B-F01_power_off_injector.sh`
- 版本化样本（Universe / 驱动 `.so`）文件名必须含**客户 ID + 版本号 + 构建日期**：`univ_custX_v3.2.1_20250315.so`
- 多架构镜像文件名必须含架构后缀：`_x86_64` / `_arm64`

### 1.3 分级标注

每项资产标注：

- **Must**：MVP 阶段（见 `E2E-MVP.md`）就必须备齐，否则 CI 无法启动
- **Should**：完整方案扩展阶段需要
- **May**：长稳 / 性能 / 可选深度场景用

---

## 2. 协议模拟器

### 2.1 总体架构

所有 in-house 模拟器（modbus / snmp / santak / lecs）由**一个 Go 静态二进制 `simctl` 承载**，协议以静态插件形式 `init()` 注册；MQTT / NATS 不重造，直接包装官方 docker 镜像。落盘布局、选型理由、HTTP 控制面 API 详见 [`e2e/simulators/README.md`](simulators/README.md)。

共性要求（Must）：

- **运行时故障注入**：通过 `run.sh inject-fault` 或直接 `POST /v1/inject` 注入：
  - 对端崩溃（`{"crash_in_ms":N}`）
  - 对端冻结（`{"hang":true}`，不回复但连接不断）
  - 返回畸形帧（`{"malform_rate":N}`，协议相关：Modbus 长度字节翻转 / SNMP `NoSuchObject` / Santak `(XXXXX\r` / LECS 校验和翻转）
  - 协议错误（`{"error_rate":N}`，Modbus 异常码 / SNMP `GenErr` / Santak `NAK\r` / LECS `RTN!=0`）
  - 响应延迟（`{"delay_ms":N,"jitter_ms":M}`）
- **点值外部可改**：`PUT /v1/points/<addr>` 实时改值；`POST /v1/points/reload` 从 `.sim.json` 热加载
- **启动 / 停止 ≤ 2s**：`run.sh start` 实现了 health-check 自旋，超时非零退出
- **单实例 ≤ 50 MB**：Go 静态编译（`CGO_ENABLED=0`），单插件常驻 20~30 MB
- **二进制 + Docker 双形态**：`scripts/build.sh` 产出 `bin/simctl`；MQTT / NATS 仅提供 docker wrapper（不打自建镜像）
- **日志 stdout 分级**：`log/slog`，`--log-level=info|debug`

### 2.2 各驱动模拟器规格

| 驱动 | 交付形态 | Must 能力 | Should 能力 | 参考实现 |
|---|---|---|---|---|
| **Modbus**（TCP + RTU 同插件） | Go 插件 `simctl modbus` | 多 slave / 四区（Coils / Discrete / Holding / Input）/ 读写（0x01-0x04 读 + 0x05/06/0F/10 写）/ 可注入异常码（默认 0x04，`--exception-code` 可改）/ 可拔 TCP 连接（hang） | RTU over Linux `socat` pty（不支持 Windows COM / RTU-over-TCP 回退）；多 TCP 端口并发；分包粘包 | [`tbrandon/mbserver`](https://github.com/tbrandon/mbserver)（server）+ [`simonvetter/modbus`](https://github.com/simonvetter/modbus)（回环测试） |
| **SNMP** | Go 插件 `simctl snmp` | v1 / v2c agent；自定义 OID 树（`.sim.json` 驱动）；可注入 `NoSuchObject` / `GenErr`；Trap 发送（`POST /v1/snmp/trap`） | v3 若产品承诺；Inform | [`slayercat/GoSNMPServer`](https://github.com/slayercat/GoSNMPServer)（agent）+ [`gosnmp/gosnmp`](https://github.com/gosnmp/gosnmp)（Trap/client 回环测试） |
| **Santak UPS** | Go 插件 `simctl santak` | MEGA-tec 风格 ASCII（Q1 / F / I 等命令模板，走 `text/template` 渲染）；TCP + serial；可注入 `NAK` / 畸形；`.sim.json` 提供电压/电流/状态字/故障码 | 多 UPS 变体（通过 `configs/santak.yaml` 的 `commands` 覆盖模板） | 自研（`plugins/santak`），对齐 `drivers/santak/protocol` 抓包 |
| **LECS** | Go 插件 `simctl lecs` | 0x7E/0x0D ASCII-hex 帧；复刻 `drivers/lecs/protocol/lecs_packet.cpp` 的 `checksum` / `LecsLen`；TCP + serial；可注入畸形帧 / RTN!=0 / hang | 多通道并发 | 自研（`plugins/lecs`），对齐 C++ 驱动侧 |

> 说明：MQTT / NATS 仍属于 E2E 依赖，但不再由 `e2e/simulators` 模块提供 wrapper；它们按外部辅助服务管理。

### 2.3 启动编排

所有模拟器必须有统一入口脚本，契约如下：

```
e2e/simulators/<driver>/run.sh start                   # 幂等；探活通过才返回 0
e2e/simulators/<driver>/run.sh stop                    # 幂等；容忍"未运行"
e2e/simulators/<driver>/run.sh inject-fault [json]     # 透传到 POST /v1/inject（body on stdin 或首参）
e2e/simulators/<driver>/run.sh inject-fault --revert   # POST /v1/inject/revert（等价 Spec{}）
e2e/simulators/<driver>/run.sh get-status              # GET /v1/status（jq/python 美化）
```

- 共享实现在 `scripts/common.sh`，per-driver `run.sh` 只设置 `DRIVER / DEFAULT_CTRL_ADDR / DEFAULT_PLUGIN_FLAGS` 三个变量后 source 公共逻辑。
- 状态文件落在 `${SIM_RUN_DIR:-.run}/<driver>.{pid,log,meta}`，允许同主机并发多个模拟器。
- 默认控制面端口：modbus 8081 / snmp 8082 / santak 8083 / lecs 8084；可用 `SIM_CTRL_ADDR` 覆盖。
- CI 脚本依赖该接口，**不允许绕过它直接 docker exec / curl 控制面**，保证模拟器行为可复现。

---

## 3. 点表资产

### 3.0 架构总览（JSON 源 → xlsx + .sim.json）

点表采用"**JSON 源单一维护、一次描述双产物**"模式，取代早期"每驱动手写一份 CSV + 单独维护一份模拟器状态"的做法：

```
e2e/point-tables/examples/NN-*.json   (人可读 JSON 源，入 git)
         │
         ├─ ptx validate               (Schema + xboard 语义级校验，CI 阻断点)
         │
         └─ ptx generate
              ├─→ <boardType>.xlsx    (给 xboard LoadManager::LoadFromExcel)
              ├─→ <caseID>.sim.json   (给 simctl modbus/snmp/santak/lecs 消费；universe 条目仅对账)
              └─→ manifest.json       (CI artifact，回链 caseID ↔ 文件路径)
```

- 契约源：[`点表-xlsx-最小规格.md`](点表-xlsx-最小规格.md)（xboard 消费侧）+ [`点表-json-schema.md`](点表-json-schema.md)（JSON 源）+ [`point-tables/schema/point-table.schema.json`](point-tables/schema/point-table.schema.json)（机读 Schema）。
- 生成器：[`tools/pointtable2xlsx`](tools/pointtable2xlsx/)（Go，子命令 `validate / generate / inspect / print-spec`）。实际二进制名为 `pointtable2xlsx`；本文与其它 README 里统一用约定俗成的别名 `ptx` 代称（参见 `e2e/tools/pointtable2xlsx/README.md` 的 `go build -o ptx.exe ...`）。
- **xlsx 不入库**：`.gitignore` 已忽略 `point-tables/generated/`；CI 或本地按需 `ptx generate` 产出 artifact，避免 git 里跟二进制。
- **`boardType` 禁复用**：xboard 的 `TemplateManager` 是 10 槽 LRU，同轮用例内复用等于命中缓存；换点表必须换 `boardType`（改 JSON 的 `board.boardType`）。

### 3.1 JSON 源最小骨架

每个 JSON 顶层结构（完整字段见 [`点表-json-schema.md`](点表-json-schema.md) §3）：

```json
{
  "schemaVersion": "1",
  "meta": { "caseID": "MVP-A-01", "description": "...", "owner": "qa@xbrother", "tags": ["modbus","basic"] },
  "board": { "boardType": "e2e.modbus.happy", "protocol": "Modbus", "language": "zh-CN" },
  "setting": { "baseInfo": { "protocol": "ModbusTcp", "retry_times": "3" } },
  "sheets": { "read": [ ... ], "write": [ ... ], "command": [ ... ] },
  "repeat": null,
  "simulator": { "defaults": { "jitter": 0 }, "overrides": [ ... ] }
}
```

### 3.2 公共测点字段（`sheets.read[]` / `sheets.write[]`）

**JSON 字段命名与 xboard xlsx 列的映射**（和仓库 schema 一致；xboard 内部字段含义参见 `drivers/foundation/src/spot_build.cpp`）：

| JSON 字段 | 必填 | xlsx 列 | 备注 |
|---|---|---|---|
| `id` | 是 | `序号` | 每 sheet 内唯一且连续；`id < 1` 或某行首列空 → xboard **静默截断整表** |
| `standardID` | 建议 | `标准化ID` | 全局唯一 |
| `standardName` | 建议 | `标准测点名称` | 人可读 |
| `dataType` | 是 | `数据类型` | `int` / `float` / `string`（xboard 侧落地到 int16/uint16/int32/int64/float32/float64/string，由渲染器 + 驱动协议上下文决定） |
| `spotType` | 建议 | `测点类型` | `采集点` / `设置点` / `计算点` |
| `isShow` | 是 | `是否展示` | 渲染器把 `true/false` → `"1"/"0"`；`false` **被 xboard 静默丢弃** |
| `unit` | 否 | `单位` | 便于人工核对 |
| `priority` | 否 | `优先级` | 默认 0 |
| `parseFunc` | 否 | `解析函数` | SNMP 驱动运行时硬编码为 `Dummy`，源值被忽略 |
| `transform` | 否 | `变比(乘法)` | 量程换算乘法系数（代替旧版 `scale` 字段） |
| `transformFunc` | 否 | `转换函数` | Lua / 预注册函数名 |
| `bitPlace` | 否 | `bit位` | `{"offset":int,"length":int?}` → `"{offset}-{offset+length-1}"`；替代旧版 `bit_field` |
| `stateMap` | 写点常用 | `状态映射` | `[{"value":"0","label":"Off"}]` → `"0=Off;1=On"` |
| `modbus` / `snmp` / `lecs` / `universe` / `santak` | 协议相关 | 协议专列 | 每条测点按 `board.protocol` 追加一个嵌套对象，见下表 |

协议特化字段（节选，完整见 Schema §5）：

| 协议 | 字段 | 渲染到 xlsx 列 |
|---|---|---|
| Modbus | `funcCode`（`"0x03"`）/ `register`（`"40001"` \| `"40001-40010"` \| `{"start":..,"end":..}`） | `功能码` / `寄存器号` |
| SNMP | `oid` / `flag`（`""` \| `"trap"`） | `OID` / `flag` |
| LECS | `cid1` / `cid2` / `cmdInfo` / `byteLength`（读支持 `"size"`、`"offset-size"`、`{"offset":..,"size":..}`） | `CID1` / `CID2` / `CMDINFO` / `字节长度` |
| Universe | `commandID`（写点以 `X` 开头）/ `offset` / `byteLength` | `命令序号` / `偏移量` / `字节长度` |
| Santak | `commandID` / `testPointCode`（读点）；`command[].santak.{label,template,responseHead,responseTail}`（命令表） | `命令序号` / `测点序号` / 命令表 5 列 |

> 原早期规格里的 `byte_order` / `scale` / `offset` / `deadband` / `alarm_high` / `alarm_low` / `period_ms` / `remark` 字段一律**不进 JSON 源**。xboard 当前 `LoadFromExcel` 不消费这些字段（字序在协议驱动内按固定规则处理；死区 / 告警阈值由 Universe 插件或上游业务承担）。如未来 schema 扩展需要它们，再同步更新 Schema + xboard 代码 + 本文档。

### 3.3 最小示例点表（MVP 必备）

覆盖策略：**每个 JSON 示例 ≥ 1 个 xboard 静默忽略陷阱**（规格 §4）。目前仓库已有 5 份 MVP 示例：

| 示例 | 协议 | 必含测试意图（静默陷阱） | 代码位置 |
|---|---|---|---|
| `examples/01-modbus-write-and-cmd.json` | Modbus TCP | 读写共存 + 状态映射（`0=关;1=开`）+ bit 位切片 + 手动 `命令表` 多分组 | `modbus_command_builder.cpp:27-44,210-228` |
| `examples/02-snmp-trap-and-write.json` | SNMPv2c | `flag=trap` 归入 `cmdTrap`；写点 `dataType` 决定 PDU 类型 | `snmp_command_builder.cpp:155-173,242-253` |
| `examples/03-lecs-bytelen-boundary.json` | LECS | 读点 `byteLength` 两段 `offset-size` vs 写点单值；`command_version` hex | `lecs_command_builder.cpp:82-86,127-138,225-228` |
| `examples/04-universe-x-cmd-repeat.json` | Universe | 命令 ID `"X"` 开头 → `controlCmds_`；同命令多 flow 合并；`repeat` 批量展开 16 点 | `universe_command_builder.cpp:28-50`、`universe_command.cpp:21-23` |
| `examples/05-santak-5col-boundary.json` | Santak | `命令表` 列数 `< 5` 整行跳过；第 4 列被复用 2 次（`cmdTpl` + `body`） | `santak_command_builder.cpp:78-82` |

### 3.4 反例点表

反例**不再单独开 `negative/` 目录**，而是作为普通 case JSON，在 `meta.tags` 里标注 `"negative"`，并（按需要）让 `ptx validate` 输出 warning 但生成器仍产出 xlsx，用于驱动 A-02 / A-04 / A-06 / A-08 / A-10 系列用例。命名建议：`NN-<protocol>-negative-<reason>.json`。典型反例矩阵（每驱动至少 1 份）：

| 反例文件（示意命名） | 故意放入的错误 |
|---|---|
| `06-modbus-illegal-address.json` | 寄存器号超出 slave 范围 / 地址重叠 / 非法功能码 |
| `07-modbus-wrong-type.json` | 用 `float` 去读本应是 `int` 的寄存器 |
| `08-modbus-rtu-mismatch.json` | `setting.baseInfo` 中波特率 / 校验位与模拟器不匹配 |
| `09-snmp-wrong-oid.json` | OID 不存在 / 团体名错误 |
| `10-santak-malformed.json` | 命令模板 < 5 列故意被 xboard 整行丢弃；或 UPS 返回畸形状态字 |
| `11-lecs-malformed.json` | CID1/CID2 非 hex / `字节长度` 校验不过 |

当前仓库 MVP 5 份示例覆盖的是**正常路径的静默陷阱**；反例 JSON 作为 MVP Must，必须在 CI 中与模拟器对应 `inject-fault` 搭配落地（见 §10.1）。

### 3.5 规模化点表（Should，不在 MVP）

规模化用 `repeat` 段内展开，不单独入库 10k 行 JSON。典型用法（完整语义见 Schema §7）：

```json
"repeat": {
  "read": [{
    "count": 10000,
    "vars": { "i": { "from": 1, "step": 1 } },
    "template": {
      "id": "${i}", "standardID": "VOLT_${i}", "dataType": "float", "isShow": true,
      "modbus": { "funcCode": "0x03", "register": "${40000 + i}" }
    }
  }]
}
```

| 示意文件 | 用途 |
|---|---|
| `examples/perf-modbus-10k.json`（repeat=10000） | 万点级规模测试（完整方案 `PERF-07`） |
| `examples/perf-modbus-100-devices.yaml`（另一格式，用于多设备编排） | 百设备级拓扑（`PERF-01`） |

### 3.6 点表与模拟器的一致性

**一次描述双产物**的设计天然闭环，无需手动对齐：

- xlsx 和 `.sim.json` 由同一份 JSON 产出；`.sim.json` 的 `address` 由 [`tools/pointtable2xlsx/internal/sim/emit.go`](tools/pointtable2xlsx/internal/sim/emit.go) 按协议规则生成，可被 `simctl` 的点存储（`internal/pointstore`）直接键入：
  - Modbus：`{funcCode}/{register}`（如 `0x03/40001`；范围写法保留，如 `0x03/40001-40010`）
  - SNMP：`{oid}`（如 `1.3.6.1.4.1.99999.1.1.0`）
  - LECS：`{cid1}/{cid2}[/{cmdInfo}]`（如 `40/42/01`）
  - Santak：`{commandID}/{testPointCode}`（如 `Q1/0`）
  - Universe：`{commandID}@{offset}`——**只生成不消费**。§2 的 in-house 模拟器只覆盖 modbus/snmp/santak/lecs 四类；Universe 是 xboard 主程序侧加载的插件（见 §4），`.sim.json` 中的 universe 条目作为"点表反向对账"的元数据保留，没有对应 `simctl` driver
- `.sim.json` 的每条 `Point` 只含 `{address, value, jitter, isWrite, ...}`，**不含独立 `dataType` 字段**，值的 JSON 原生类型（number / string / bool）隐式承载类型信息；如需区分 `int` 与 `float`，由 JSON 源 `dataType` + 对应驱动渲染器在模拟器侧转型（如 SNMP 插件的 `mapType` 启发式升格）。
- 运行时消费链路：`run.sh start` 读取环境变量 `SIM_POINTS=<caseID>.sim.json` 后透传给 `simctl <driver> --points <file>`（`simctl` 无 `start` 子命令，启动即阻塞）；运行期可 `PUT /v1/points/<addr>` 在线改值、`POST /v1/points/reload` 热加载同一 JSON。
- CI 仍做双向校验：
  - 驱动采集到的值 == `.sim.json` 声明的 `value`（功能层断言）
  - xlsx 中每一行读/写点都能在 `.sim.json` 里按规则找到对应 `address`（生成器回归；由于两者同源，不一致即生成器 bug）

---

## 4. Universe 驱动兼容性样本

### 4.1 目的

XBoard 客户现场有大量 case-by-case 定制的 Universe 插件（脚本 / 表达式形态）。主版本升级**不得破坏这些插件的加载与运行**。

### 4.2 样本分级

| 级别 | 存放位置 | 含义 | MVP Must |
|---|---|---|---|
| **L1 最小回调样本** | `universe-samples/minimal/` | 调用每一个公开 Universe API 的空实现；编译产物 `.so` + 源码 + 对应点表 + README | ✅ |
| **L2 客户定制代表** | `universe-samples/customer-like/` | 模拟 2~3 个典型客户的定制业务（电表转换、历史比对、双机主备切换表达式等）；**可脱敏复刻真实客户代码结构，但不得含客户机密** | ✅（至少 1 个） |
| **L3 异常样本** | `universe-samples/faulty/` | 故意做坏的插件：加载时抛异常 / 运行时死循环 / OOM / 阻塞回调；用于回归 "插件炸了不拖垮主进程" | ✅（至少 3 个异常类型） |
| **L4 历史版本矩阵** | `universe-samples/legacy/` | N-2 / N-1 版 XBoard 时期构建的 `.so` 原物 | Should（进 Plus） |

### 4.3 每个样本的交付要求

每个 Universe 样本目录必须包含：

```
<sample_id>/
├── src/                    # 源码（便于复盘）
├── bin/<sample>.so         # 编译产物（至少 x86_64；产品承诺 arm64 则也要 arm64）
├── point-table.json        # 对应点表 JSON 源（§3 格式）；xlsx + .sim.json 由 ptx generate 产出
├── expected_behavior.md    # 人读：该插件的预期行为（以便验收）
└── build.sh                # 如何重编（至少写清楚编译器 / 头文件版本）
```

> 历史样本可保留 `point-table.csv` 原物以证明"老点表被新版兼容"，但**新增样本一律走 JSON 源**。`expected.sim.json` 由 `ptx generate` 从 JSON 自动产出，不再手写。

### 4.4 强制约束

- `minimal` 与 `customer-like` 必须**定期用当前主干重编一次**以证明"能被新版编译"
- `legacy` **严禁**用新版重编——它的价值在于"老物可被新版加载"
- 新版发布前，CI 必须跑：用新版主程序 × L1 / L2 / L4 所有样本

---

## 5. Drivers ABI 兼容性样本（C++ 定制 `.so`）

### 5.1 目的

客户现场存在用**旧头文件 + 旧编译器**编译的 C++ 驱动 `.so`。升级 XBoard 不得破坏这些 `.so` 的加载与调用（ABI 兼容承诺）。

### 5.2 样本分级

| 级别 | 存放位置 | 含义 | MVP Must |
|---|---|---|---|
| **L1 旧头文件样本** | `driver-so-samples/old-headers/` | 用 N-2 版本的 SDK 头文件 + 当年的 toolchain 编译的 `.so`；代码覆盖完整驱动接口 | ✅（至少 1 个） |
| **L2 多编译器版本** | `driver-so-samples/multi-toolchain/` | 同一份源码用不同 gcc 版本 / 不同 libstdc++ 编译的多个 `.so`（至少 gcc 9 / gcc 11） | Should |
| **L3 符号冲突样本** | `driver-so-samples/symbol-conflict/` | 故意链接不同版本 OpenSSL / protobuf / abseil 的 `.so`，验证第三方符号冲突不影响主程序 | Should |
| **L4 dlclose 样本** | `driver-so-samples/unload-safe/` | 支持运行期卸载、且内部有线程 / 回调；用于回归"卸载后无残留" | Should |

### 5.3 每个样本的交付要求

```
<sample_id>/
├── src/                    # 源码
├── bin/<sample>.so         # 编译产物（x86_64 必有；arm64 按产品承诺）
├── build.meta.json         # 编译器 / libstdc++ 版本 / 链接的第三方库版本
├── symbol-check.sh         # 符号表关键项检查脚本（`nm -D` 输出 + 期望符号清单）
├── point-table.json        # 对应点表 JSON 源（§3 格式）
└── README.md               # 该样本保护的是哪种 ABI 情形
```

### 5.4 强制约束

- `old-headers` **不得**用当前主干重编——重编即破坏其"旧 ABI 物证"价值
- `build.meta.json` 缺失的样本视为无效资产（无法复现 = 不能作为兼容性证据）
- 新版发版前，CI 必须跑：用新版主程序 × L1 / L2 所有样本加载 + 1 次采集

---

## 6. 故障注入工具

### 6.1 网络层（Must）

| 工具 | 用途 | 存放 |
|---|---|---|
| `tc` + `netem` | 丢包 / 延迟 / 抖动 / 乱序（对应 B.J01~J04） | 系统自带，脚本在 `fault-injection/network/` |
| `iptables` DROP / REJECT | 网络分区（对应 B.F05） | 同上 |
| `docker pause` / `kill -9` | 对端冻结 / 崩溃（对应 B.F03 / F04） | 同上 |
| `socat` 虚拟串口 | RTU 测试用；可中途断 pair 模拟拔线 | 同上 |

### 6.2 链路层（Should，MVP 用 docker 等价替代）

| 工具 | 用途 |
|---|---|
| USB 继电器 | 物理拔网线 / 串口线 / 电源（对应 B.F02 真实物理故障） |
| 可编程电源 | 模拟被采集设备掉电（对应 B.F01） |

> MVP 阶段这两类没有硬件可用时，用 `docker stop` / `ip link set down` 作为等价替代；Plus 阶段必须有真物理器材，否则物理层故障回归存在盲区。

### 6.3 模拟器侧（Must）

见 §2.1 通用要求——所有 in-house 模拟器（modbus / snmp / santak / lecs）自带 HTTP 控制面 `POST /v1/inject` + `POST /v1/inject/revert`，前置由各自 `run.sh inject-fault [json|--revert]` 调用。MQTT / NATS 作为 docker wrapper 不原生支持注入语义丰富度，仅支持 `kill` / `restart`（由各自 `run.sh inject-fault` 在 docker 层实现），**不要试图对它们下 `{"error_rate":...}` 之类的 JSON**。

### 6.4 注入脚本规范

每个故障注入脚本必须：

- 幂等（重复调用不叠加）
- 提供 `--revert` 开关一键清除（避免污染后续用例）
- 注入后返回"注入成功"的可验证信号（如 `tc qdisc show` 输出包含 netem）
- 在 CI 日志中打印注入参数快照

---

## 7. 观测与取证工具

### 7.1 进程级采样（Must，对应 `E2E-MVP.md` §E.1）

每条用例开始前 + 结束后自动采集。采集脚本存放于 `observers/proc-snapshot.sh`，产出 JSON：

```json
{
  "pid": 12345,
  "cpu_percent": 12.3,
  "rss_mb": 280,
  "vsz_mb": 1024,
  "threads": { "total": 48, "by_name": { "collect-w": 16, "north-mqtt": 4, "..." : "..." } },
  "fd_count": 120,
  "sockets": { "tcp_established": 18, "tcp_close_wait": 0, "tcp_fin_wait2": 0 },
  "disk_write_bytes_total": 123456,
  "disk_usage_bytes": { "/data": 4096 },
  "core_dumped": false
}
```

### 7.2 工具清单（容器内必装 / 宿主必装）

| 工具 | 位置 | 用途 |
|---|---|---|
| `ps` / `top` / `pidstat` | 容器 | 进程视图 |
| `/proc/<pid>/*` 读取权限 | 容器 | 进程级真相 |
| `ss -tupn` | 容器 | socket 视图（比 `netstat` 快） |
| `iostat -x` | 容器 or 宿主 | 块设备视角 |
| `df` / `du` / `lsblk` / `blkid` | 容器 or 宿主 | 磁盘占用与介质识别 |
| `tcpdump` / `tshark` | 宿主 | pcap 取证（失败用例归档） |
| `gdb` / `addr2line` / `eu-addr2line` | 宿主 | core / minidump 分析 |
| `prometheus` | 宿主 | 抓取 `/metrics`（若业务侧已导出） |

### 7.3 CI 归档策略

每条用例必须归档：

- 进入前 / 结束后两份 `proc-snapshot.json`
- `/metrics` 快照两份（若端点可用）
- 失败用例额外归档：`dmesg` 节选、业务日志、pcap（≤ 100 MB，超出按时间截取）、点表、配置、模拟器状态

归档保留至少一个迭代周期，用于趋势回归比对。

---

## 8. 配置与镜像

### 8.1 XBoard 配置模板（Must）

| 文件 | 用途 |
|---|---|
| `configs/default-zero-disk.yaml` | 默认出厂配置（零落盘，对应 `MVP-F-04`） |
| `configs/default-zero-disk-with-mqtt.yaml` | 同上 + 接 1 个 MQTT broker，用于采集 + 单北向闭环 |
| `configs/smoke.yaml` | 冒烟用最小配置 |

所有配置文件里**禁止**出现真实客户密钥、真实设备 IP、真实证书。敏感项用占位符（`<BROKER_HOST>` / `<MQTT_PASSWORD>`）并通过环境变量注入。

### 8.2 容器镜像（Must）

- **XBoard 被测镜像**：CI 构建产物，tag 规则与 git SHA 对齐
- **in-house 模拟器**：统一为**一个 Go 静态二进制 `bin/simctl`**（`scripts/build.sh` 产出，CGO off），不打自建镜像；CI 把它当 artifact 分发即可
- **辅助服务官方镜像**：若测试场景需要 MQTT / NATS，由 E2E 编排层单独管理其官方镜像版本；不再由 `e2e/simulators` 内部脚本锁定
- **同一轮 E2E 使用的所有镜像 SHA + `simctl` 版本 必须记录到当次运行的元数据中**

### 8.3 镜像存储与拉取

- 有内部 Registry：官方辅助镜像 mirror 到内部（`registry.internal/e2e/`），离线环境也能拉
- 无内部 Registry：资产仓库内提供 `load.sh` 从本地 tar 加载；`simctl` 二进制可直接放 CI artifact / LFS

### 8.4 宿主环境约定

| 项 | 要求 |
|---|---|
| OS | 与生产目标宿主相同大版本（如 Ubuntu 20.04） |
| 内核 | ≥ 4.19（`netem` 高级特性） |
| Docker | ≥ 20.10 |
| cgroup | v2（若生产是 v2） |
| 时区 / NTP | 与生产一致；单独一组用例需要"时钟跳变"能力（对应 `DEP-06`） |
| `core_pattern` | 固定到可采集目录，避免 core 落在随机位置 |

---

## 9. 资产版本化与维护

### 9.1 仓库策略

- 所有小体积资产（点表、配置、脚本、源码）**直接进 git**
- 大体积资产（`.so` / 容器镜像 / legacy 二进制）用 **git-lfs** 或独立资产仓库，但必须在主仓库内保留**引用索引**（`e2e/assets.lock` 记录 SHA256 + 下载地址）

### 9.2 每份资产的元数据（Must）

每个资产目录的 `README.md` 必须写清楚：

1. 负责人（GitHub / 内部 ID）
2. 创建时间 / 最后更新时间
3. 对应的用例 ID（反链到 `E2E-测试方案.md` 或 `E2E-MVP.md`）
4. 该资产保护的是什么（业务契约 / ABI / 兼容性 / 规模）
5. 何时可以退役

### 9.3 过期资产处理

- 对应用例被删除 → 资产归档到 `e2e/_archive/` 保留 2 个版本周期，之后清理
- 客户已下线的定制 Universe → 从 `customer-like/` 移到 `legacy/`，不再期望主干重编

### 9.4 资产审计

每个迭代末 SRE 对照本文档跑一次 `audit.sh`：

- 所有 Must 项是否齐全
- 所有资产 README 是否有负责人
- 所有资产是否至少半年内被 CI 引用过（否则视为死物）

---

## 10. 准备状态自检表

**用法**：E2E 开跑前、每次环境迁移前、换人接手前，逐条勾选。任何一条 ❌ 都必须阻止 E2E 进入正式回归。

### 10.1 MVP 必备（合入 MVP 前必须全部 ✅）

- [ ] 4 个 in-house 插件（`modbus` / `snmp` / `santak` / `lecs`）可由 `simctl` 启动；`run.sh {start|stop|inject-fault|get-status}` 契约齐全
- [ ] `tools/pointtable2xlsx` 全绿：`go test ./...` + `ptx validate` + `ptx generate` 三件套 CI 通过
- [ ] `point-tables/examples/` 下 5 份 MVP 示例（01~05）覆盖对应协议的至少 1 个 xboard 静默忽略陷阱
- [ ] 每份示例的 `.sim.json` 产物能被对应 `simctl <driver>` 插件消费（`simctl <driver> --points <caseID>.sim.json`；Universe 对应的 `.sim.json` 条目只做生成/对账，不跑 simctl）
- [ ] 每驱动至少 1 份反例点表 JSON（`meta.tags` 含 `"negative"`），并在 CI 中与 `run.sh inject-fault` 搭配落地
- [ ] Universe L1 最小回调样本 1 个 + L3 异常样本至少 3 类
- [ ] Drivers ABI L1 旧头文件样本至少 1 个
- [ ] 网络层故障注入脚本（netem / iptables / docker pause / kill -9）幂等且带 `--revert`
- [ ] `observers/proc-snapshot.sh` 能产出标准 JSON
- [ ] `configs/default-zero-disk.yaml` 存在、通过 schema 校验、不含敏感信息
- [ ] 容器镜像可离线加载（若环境离线）
- [ ] `e2e/README.md` 写清维护负责人

### 10.2 完整方案扩展阶段（进入 Plus 前逐项补齐）

- [ ] Universe L2 客户定制代表（脱敏）至少 3 个
- [ ] Universe L4 legacy 二进制（N-2 / N-1）
- [ ] Drivers ABI L2 多编译器样本
- [ ] Drivers ABI L3 符号冲突样本
- [ ] MQTT broker（合法 / 过期 / 自签 / 主机名错 四套 TLS 证书，对应 `scripts/gen-tls.sh` 的 `server.crt` / `server-expired.crt` / `server-wrongcn.crt`）
- [ ] NATS 服务端认证 + TLS
- [ ] 规模化点表 JSON（万点级，通过 `repeat.count=10000` 展开）
- [ ] 物理层故障注入（USB 继电器、可编程电源）
- [ ] 多架构镜像（arm64 + x86_64）

### 10.3 长稳与性能阶段（进入 72h / 规模 前）

- [ ] 百设备级拓扑配置
- [ ] 长周期 TSDB 样本数据
- [ ] 时钟跳变注入能力
- [ ] 持续运行监控面板（Grafana + Prometheus）

---

> 本清单与 `E2E-测试方案.md` / `E2E-MVP.md` 一起维护；任何一条新用例进入方案，都必须同步在本清单增加它所需的前置资产，否则用例视为未落地。
