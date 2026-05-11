# E2E Simulators 架构设计

> 本文档描述 `e2e/simulators` **当前已落地**的实现形态，而不是历史 review 时的缺口清单。凡与旧讨论不一致时，以当前源码为准。

---

## 1. 范围

`e2e/simulators` 现在只承载四个 in-house 协议模拟器：

- `modbus`
- `snmp`
- `santak`
- `lecs`

它们都由统一二进制 `simctl` 承载，并共享同一套：

- `.sim.json` 点值装载
- 故障注入
- HTTP 控制面
- 运行日志
- sim trace

`mqtt` / `nats` 已从本模块移除，不再属于 `e2e/simulators` 的代码范围。

---

## 2. 总体分层

```text
+------------------------------------------------------------+
| run.sh / CI / curl                                         |
+-----------------------------+------------------------------+
                              |
                              v
+------------------------------------------------------------+
| simctl (cmd/simctl)                                        |
| - Cobra CLI                                                |
| - plugin registry                                          |
| - shared runtime wiring                                    |
+-----------------------------+------------------------------+
                              |
        +---------------------+---------------------+
        |                     |                     |
        v                     v                     v
+---------------+    +---------------+    +------------------+
| pointstore    |    | fault.Profile |    | control.Server   |
| .sim.json     |    | Guard()       |    | /v1/*            |
+---------------+    +---------------+    +------------------+
        |                     |                     |
        +---------------------+---------------------+
                              |
                              v
+------------------------------------------------------------+
| protocol plugins                                           |
| modbus | snmp | santak | lecs                              |
+------------------------------------------------------------+
```

职责边界：

- `cmd/simctl` 只做装配，不放协议细节。
- `internal/*` 提供协议无关的共享能力。
- `plugins/*` 只处理各自的线协议、地址格式和故障表现。
- `run.sh` 只负责把默认 YAML / env / CLI 组合成统一启动入口。

---

## 3. 共享运行时

### 3.1 `cmd/simctl`

负责：

- 通过插件注册表装配子命令
- 加载 `.sim.json` 为 `pointstore`
- 创建 `fault.Profile`
- 创建 `control.Server`
- 给支持的插件注入 `--config-file`
- 在加载 YAML 后重新应用显式 CLI 覆盖

当前配置优先级为：

1. 插件 flag 默认值
2. `--config-file` 对应 YAML
3. 显式 CLI 参数
4. `run.sh` 通过环境变量展开成的 CLI 参数

### 3.2 `internal/pointstore`

职责：

- 加载 `pointtable2xlsx` 产出的 `.sim.json`
- 提供线程安全的 `Get / Set / Reload / Snapshot`
- 作为控制面与协议插件之间的唯一共享点值源

### 3.3 `internal/fault`

职责：

- 保存当前故障配置
- 通过 `Guard(ctx)` 统一输出 `Proceed / Drop / Malform / Exception`
- 支持 `delay / jitter / error_rate / malform_rate / hang / crash`

### 3.4 `internal/control`

统一暴露：

- `GET /v1/health`
- `GET /v1/status`
- `POST /v1/inject`
- `POST /v1/inject/revert`
- `GET /v1/points`
- `GET /v1/points/<addr>`
- `PUT /v1/points/<addr>`
- `POST /v1/points/reload`
- `POST /v1/shutdown`

新增的共享骨架能力：

- **协议 ready 状态**：`/v1/health` 只有在协议监听真正 ready 后才返回 200
- **pointstore sync hook**：控制面 `PUT / reload` 后可通知插件刷新自己的传输层缓存
- **插件扩展路由**：例如 `snmp` 挂载 `POST /v1/snmp/trap`

### 3.5 `internal/trace`

sim trace 是 simulator 侧的事实记录，用于把：

- 测试意图
- simulator 实际回包/改值
- xboard 侧观测

串成一条可核对链路。

---

## 4. 插件设计

### 4.1 Modbus

`modbus` 现在不是简单调用 `mbserver.ListenTCP/ListenRTU`，而是：

- 继续复用 `mbserver` 的寄存器模型和功能码处理函数
- 由插件自己管理 TCP / RTU 的收包、判帧、回包
- 在插件层完成 `slave-id / unit-id` 过滤

关键点：

- 支持 TCP + RTU
- 读功能码：`0x01` ~ `0x04`
- 写功能码：`0x05` / `0x06` / `0x0F` / `0x10`
- `PUT /v1/points/*` 与 `POST /v1/points/reload` 可通过 sync hook 回写到底层寄存器区
- Modbus 写请求会反向写回 `pointstore`
- 地址解析支持单点与范围起始地址（如 `0x03/40001-40010`）

### 4.2 SNMP

`snmp` 基于 `GoSNMPServer + gosnmp`，当前能力包括：

- GET / GETNEXT / GETBULK / WALK
- SET
- `POST /v1/snmp/trap` 主动发 Trap
- 读写 community 分离
- 动态 OID 重建

关键点：

- 读 community 和写 community 可以不同
- 如果两者相同，则同一个 SubAgent 同时承担读写
- 如果点表通过 reload 或控制面新增了新 OID，sync hook 会重建 OID 表
- SET 成功后写回 `pointstore`

### 4.3 Santak

`santak` 为自研 ASCII UPS 协议模拟器：

- 支持 TCP / serial
- 命令集由 YAML 模板驱动
- 读值直接查 `pointstore`
- 启动时在协议监听 ready 后标记控制面健康

### 4.4 LECS

`lecs` 为自研 `0x7E ... 0x0D` ASCII-hex 帧协议模拟器：

- 支持 TCP / serial
- 复刻 LECS 帧长与校验算法
- 请求直接查 `pointstore`
- 启动时在协议监听 ready 后标记控制面健康

---

## 5. 启动链路

单个模拟器启动顺序如下：

1. 执行 `e2e/simulators/<driver>/run.sh start`
2. wrapper 组装：
   - `--points`
   - 默认 YAML（`--config-file` 或 Santak 的 `--config`）
   - 环境变量转换出的 CLI 覆盖
3. `simctl` 创建共享运行时
4. 控制面先启动
5. 插件启动协议监听
6. 插件调用 `MarkProtocolReady()`
7. `run.sh` 轮询 `/v1/health` 成功后返回

这意味着当前的 `healthy` 定义已经从：

- 过去：控制面活着

升级为：

- 现在：协议侧已经 ready，可开始 E2E 访问

---

## 6. 运行时数据流

### 6.1 点值装载

```text
pointtable2xlsx
  -> *.sim.json
  -> simctl --points ...
  -> pointstore.Load()
  -> plugin 读取当前点值
```

### 6.2 控制面改值

```text
PUT /v1/points/<addr>
  -> pointstore.Set()
  -> control sync hook
  -> plugin 刷新自己的协议侧缓存（如 Modbus 寄存器区 / SNMP OID 表）
```

### 6.3 热重载

```text
POST /v1/points/reload
  -> pointstore.Reload(sim.json)
  -> control sync hook
  -> plugin 刷新协议侧缓存
```

### 6.4 故障注入

```text
POST /v1/inject
  -> fault.Profile.Apply()
  -> request path 调用 Guard(ctx)
  -> 不同协议按各自方式表现 Drop / Malform / Exception
```

### 6.5 Trace

协议插件在以下场景发出 trace：

- 启动
- 控制面注入故障
- 协议回包 / 异常回包
- 写请求引起的点值变化
- Trap / Notify 等异步事件

---

## 7. 配置策略

### 7.1 `run.sh` 默认配置源

- `modbus/run.sh` 默认加载 `configs/modbus.yaml`
- `snmp/run.sh` 默认加载 `configs/snmp.yaml`
- `lecs/run.sh` 默认加载 `configs/lecs.yaml`
- `santak/run.sh` 默认加载 `configs/santak.yaml` 作为命令模板配置

### 7.2 覆盖规则

默认 YAML 只提供运行时基线，仍允许：

- 环境变量覆盖 wrapper 里的默认参数
- 直接附加 CLI 参数覆盖 wrapper 生成的参数

因此当前配置策略是：

`YAML baseline + env / CLI override`

---

## 8. 当前完成度

已经具备真实能力的部分：

- `modbus`
  - 真实协议读写
  - unit-id 过滤
  - 线侧与 pointstore 双向同步
- `snmp`
  - GET / WALK / SET
  - Trap 发送
  - 读写 community 分离
  - 动态 OID 重建
- `santak`
  - 自研 TCP / serial 协议实现
- `lecs`
  - 自研 TCP / serial 协议实现

---

## 9. 已知限制

- Windows 仍不是 RTU / serial 的目标运行环境；这几类场景继续以 Linux `/dev/pts/*` 为准。
- SNMPv3 仍未进入本模块范围。
- Santak 的 YAML 目前仍聚焦命令模板，不像 `modbus/snmp/lecs` 那样使用统一的 `--config-file` 入口。

---

## 10. 结论

`e2e/simulators` 当前已经从“统一框架 + 多协议原型”演进为“统一框架 + 四个真实可跑的 in-house 协议模拟器”：

- 共享骨架负责配置、控制面、故障注入、trace
- 协议插件负责各自的线协议和地址语义
- wrapper 只负责启动编排，不再承载协议实现

这使后续扩展新协议时可以继续复用同一套：

- `simctl` 子命令注册
- `pointstore`
- `fault`
- `control`
- `trace`

而不需要重新发明一套 simulator 基础设施。
