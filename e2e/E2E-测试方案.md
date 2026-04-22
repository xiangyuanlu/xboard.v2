# XBoard v2 E2E 测试场景方案



---

## 0. 目录

- [1. 被测系统形态与测试分层](#1-被测系统形态与测试分层)
- [2. 核心前置资产](#2-核心前置资产)
- [3. 测试场景清单](#3-测试场景清单)
  - [3.1 冒烟（L0 · CI 必过）](#31-冒烟l0--ci-必过)
  - [3.2 采集驱动功能与兼容性](#32-采集驱动功能与兼容性)
  - [3.3 采集通道稳定性 & 弱网](#33-采集通道稳定性--弱网)
  - [3.4 北向通道](#34-北向通道)
  - [3.5 Universe 驱动兼容性](#35-universe-驱动兼容性)
  - [3.6 Drivers ABI 兼容性](#36-drivers-abi-兼容性)
  - [3.7 应用层协同](#37-应用层协同)
  - [3.8 实时值 & 数据一致性](#38-实时值--数据一致性)
  - [3.9 配置与热更](#39-配置与热更)
  - [3.10 持久化开启模式（TF 卡 SKU）：掉电恢复与数据保真](#310-持久化开启模式tf-卡-sku掉电恢复与数据保真)
  - [3.11 并发 / 高频 / 规模压测](#311-并发--高频--规模压测)
  - [3.12 安全与边界](#312-安全与边界)
  - [3.13 升级与兼容矩阵](#313-升级与兼容矩阵)
  - [3.14 可观测性](#314-可观测性)
  - [3.15 部署与运维](#315-部署与运维)
  - [3.16 默认零落盘（eMMC 主存储）& eMMC 寿命保障](#316-默认零落盘emmc-主存储-emmc-寿命保障)
  - [3.17 关键历史故障回归（Bug Regression Guard）](#317-关键历史故障回归bug-regression-guard)
  - [3.18 进程级健康基线（OS / 容器层观测）](#318-进程级健康基线os--容器层观测)
  - [3.19 业务 Prometheus 指标矩阵](#319-业务-prometheus-指标矩阵)
- [4. 场景优先级矩阵](#4-场景优先级矩阵)
- [5. CI 集成要求](#5-ci-集成要求)
- [6. 每条用例统一的验收条目](#6-每条用例统一的验收条目)
- [7. 架构已识别问题的回归锚点](#7-架构已识别问题的回归锚点)
- [8. 待产品 / 架构输入清单（Open Inputs）](#8-待产品--架构输入清单open-inputs)
- [9. 评审质询清单（Open Questions for Product Review）](#9-评审质询清单open-questions-for-product-review)

---

## 1. 被测系统形态与测试分层

不同场景使用不同深度的被测形态，便于裁剪 CI 时间：

| 分层 | 目的 | 被测形态 |
|---|---|---|
| L0 冒烟 | 容器拉起 / 关键端口 / 基本可用 | 单容器默认配置 |
| L1 基本功能 | 单驱动 × 单北向闭环 | 单容器 + 单个模拟器 |
| L2 集成场景 | 多驱动 / 多北向 / 多 app 协同 | 单容器 + 多模拟器 + 多北向 |
| L3 故障注入 | 弱网 / 进程崩溃 / 磁盘 / OOM / 时钟 | 被测容器 + 故障注入侧车 |
| L4 兼容性 | Universe / C++ ABI / 点表 / 配置 / 升级 | 历史版本矩阵 × 新版本 |
| L5 长稳 & 性能 | 24h / 72h、万级点位、高频采集 | 贴近生产规模的拓扑 |

---

## 2. 核心前置资产

以下资产是场景得以成立的必备条件，本身不是被测对象：

- **协议模拟器**：Modbus TCP、Modbus RTU、SNMP v1 / v2c / v3、IEC 104、IEC 61850、Santak UPS、LECS、HTTP 服务端、MQTT broker、NATS 服务端、CTCC、HNEP、FTP 服务端
- **参考点表集**：每种驱动 × 典型数据类型（bool / int16 / uint16 / int32 / int64 / float32 / float64 / 字符串 / 位域）× 典型字序大小端 × 典型量程与死区
- **参考设备模型**：含地址、刷新周期、告警阈值、计算点、引用其他点的表达式
- **弱网与故障注入能力**：丢包 / 延迟 / 抖动 / 分区 / 重连 / MTU / carrier / DNS / 时钟
- **兼容性样本库**：至少 N-2 个历史版本的 Universe 插件、C++ 定制 `.so`、旧格式点表与配置
- **规模化数据**：万点位级点表、百设备级拓扑、长周期历史数据样本

---

## 3. 测试场景清单

### 3.1 冒烟（L0 · CI 必过）

| ID | 场景 |
|---|---|
| S-SMK-01 | 容器内 `xboard` 主进程、watchdog 进程、各 app 进程全部拉起，观察窗口内无 core / 无退出 |
| S-SMK-02 | 关键端口（API、gRPC、默认北向）监听成功 |
| S-SMK-03 | 默认配置含 1 个 Modbus TCP 设备对接内置模拟器，1 次采集成功，API 能读到实时值 |
| S-SMK-04 | 版本号 / 构建号 / 已加载插件清单 / 应用列表 API 可查询 |
| S-SMK-05 | `SIGTERM` 后在 SLA 内优雅退出，无僵尸、无残留共享内存 / 命名管道 |
| S-SMK-06 | 首次冷启动时间、重启恢复时间在阈值内 |

### 3.2 采集驱动功能与兼容性

对每一种驱动均覆盖 **"建点表 → 加设备 → 起采集 → 读值 / 控制 → 校验 → 删设备"** 完整闭环；并对每种驱动都必跑一组"反例"。

#### 3.2.1 正向闭环

| ID | 协议 | 必测点 |
|---|---|---|
| S-COL-MBT-* | Modbus TCP | 功能码 01/02/03/04/05/06/0F/10；int16 / uint16 / int32 / int64 / float / double / 位；大小端 & 字序全排列；多从站（unit id）；多寄存器跨边界；读失败重试；控制写回显；广播写 |
| S-COL-MBR-* | Modbus RTU | 同上 + CRC 校验错 + 帧间隔 + 奇偶校验；半双工收发；多设备同总线 |
| S-COL-SNMP-* | SNMP | v1 / v2c / v3（auth+priv）；GET / GET-NEXT / WALK / TRAP；超时与重试；非法 OID；MIB 表批量读取 |
| S-COL-104-* | IEC 104 | `STARTDT / STOPDT / TESTFR`、U/S/I 帧；总召唤、遥测 / 遥信上送；遥控 / 遥调 SBO；**两套 104 / 104new 并存互不干扰**（回归架构 §3.4） |
| S-COL-61850-* | IEC 61850 | 连接建立、MMS 读写、报告控制块、数据集订阅、遥控 SBO |
| S-COL-SNT-* | Santak UPS | 全点位采集、异常电压 / 频率告警、模拟断电 |
| S-COL-LECS-* | LECS | 协议特定帧解析、边界异常帧被丢弃且不崩溃 |
| S-COL-HTTP-* | HTTP 采集 | GET / POST、JSON / XML 解析、鉴权头、证书校验、超大 body |
| S-COL-CTCC-* | CTCC | 注册 / 心跳 / 上报 / 下行 |
| S-COL-HNEP-* | HNEP | 协议专属流程 |
| S-COL-VIR-* | 虚拟设备 / 计算点 | 表达式求值、引用其他点、循环依赖检测、单位换算 |

#### 3.2.2 反例（每驱动都必跑）

- 非法地址 / 越界地址 / 非法数据类型 / 非法值域 → **不崩溃**，产生明确错误码与日志
- 点表加载失败、部分点失败 → 其余点仍正常采集
- 设备配置热增 / 热删 / 热改 → 不影响其他设备、不丢值、不双采
- 大量设备同时上线 / 同时下线
- 点表中单点刷新周期极小（如 10 ms）→ 不拖垮调度器

#### 3.2.3 点表 / 模板 / CMDB 兼容性

这一组场景单独列出，是因为 `architecture.md` 明确指出 `BoardInfo` **没有 schema 版本号**，设备模型强依赖 Excel 列约定与 CMDB 载入路径；如果不单测，升级时最容易出现"程序能启动，但设备模型语义悄悄变了"。

| ID | 场景 |
|---|---|
| S-MODEL-01 | Excel 点表导入：sheet 名、列顺序、可选列缺失、额外列存在时，兼容策略与产品文档一致 |
| S-MODEL-02 | JSON 点表 / 资源配置导入兼容旧版本格式；旧模板在新版本可直接加载或被明确拒绝并给出原因 |
| S-MODEL-03 | 同一份设备模型通过 本地 JSON / HTTP / gRPC（**若产品承诺支持**）导入后，生成的设备 / 点位语义一致 |
| S-MODEL-04 | 大型点表导入 / 更新时，不出现"部分导入成功但设备模型语义不一致" |
| S-MODEL-05 | 若产品仍对外承诺 DB 模板源 / 远程 CMDB，则同样必须闭环验证；若当前版本不支持，安装包、文档、API 回包都必须明确为"不支持" |

### 3.3 采集通道稳定性 & 弱网

> **本节目标**：考验采集驱动的**抗干扰能力**与**故障识别能力**这对矛盾诉求。
>
> - 网络 / 总线**抖动**时，驱动自行重试、桥接过去，**不得误报"设备中断"**
> - 被采集侧**真故障**（设备掉电、网线 / 串口线掉落、对端崩溃或长时间无应答等）时，**必须在 SLA 内产生"设备中断"告警**
> - 故障恢复后，驱动**自动恢复采集**、告警**自动清除**

#### 3.3.1 真故障——必须快速产生"设备中断"告警

每条用例的共同结构：稳定采集 → 注入故障 → **在 SLA 内看到设备中断告警** → 清除故障 → 采集与告警自动恢复。

| ID | 故障类型（被采集侧视角） | 覆盖协议 |
|---|---|---|
| F-01 | 被采集设备**掉电 / 关机** | 全部 |
| F-02 | 网线物理断开（对端 NIC carrier lost） | 网络型全部 |
| F-03 | 串口线物理断开（DTR/CTS 触发 或 长期无字节） | Modbus RTU、Santak、LECS 等串口型 |
| F-04 | 对端应用进程崩溃（TCP FIN / RST 立即可见） | 网络型全部 |
| F-05 | 对端应用进程被冻结（TCP 连接仍在但**永不应答**） | 网络型全部 |
| F-06 | 网络分区（对端不可达，既不 FIN 也不 RST） | 网络型全部 |
| F-07 | TCP half-open（对端异常重启，本端长时间感知不到） | 网络型全部 |
| F-08 | 对端应答畸形 / 协议错帧持续出现 | 按协议适配 |
| F-09 | 对端鉴权 / 会话失效且拒绝重建 | SNMPv3、61850、HTTP 鉴权型 |

**统一验收**：

- 故障注入后，在 **明确定义的 SLA 内**（按协议和部署等级在配置/产品规范中给出）产生 **设备中断** 告警
- 中断告警含足够定位信息（设备 / 链路 / 最后成功时间 / 失败原因分类）
- 故障清除后，**无需人工干预**自动恢复采集，并 **自动清除** 中断告警
- 全过程无 core、无 fd / 线程 / 内存泄漏、无线程静默退出（强制回归架构 §2.7 / §8.1 "线程消失"问题）

#### 3.3.2 抖动——必须抗住，不得误告警

每条用例的共同结构：稳定采集 → 注入干扰并持续一段时间 → **全程不应出现"设备中断"告警** → 停止干扰 → 观察窗口内采集数据完整性符合预期。

| ID | 干扰类型 | 典型参数（可按平台调整） |
|---|---|---|
| J-01 | 随机丢包 | 30% / 120s、70% / 60s、15% + 200ms 延迟 / 120s |
| J-02 | 固定延迟 / 延迟抖动 | 500ms ± 200ms / 120s |
| J-03 | 短时分区后恢复 | 反复 5s DROP / 5s 放通 |
| J-04 | 偶发大延迟毛刺 | 间歇 1~2s 级毛刺，平均延迟正常 |
| J-05 | MTU 异常 / 大包分片丢失 | 对大寄存器读 / 大报文敏感协议重点测 |
| J-06 | TCP 连接风暴 | 对端频繁主动关连接 / 重连（不掉线只是抖动） |
| J-07 | DNS 解析偶发失败 / 延迟（使用域名时） | 解析成功率与超时交替 |
| J-08 | 串口抖动 | 偶发 CRC 错、帧间隔畸变、短暂噪声，**不构成长时间静默** |
| J-09 | 时钟轻微跳变 | NTP 校时级别的秒级微调 |

**统一验收**：

- 干扰全程 **无设备中断告警**（误告警一次即失败）
- 采集数据完整性满足用例预期（例如成功率 100% 或按协议允许的失败重试策略内）
- 干扰期间 CPU / 内存 / 句柄曲线平稳，不出现"越抖越慢"的退化
- 干扰停止后采集速率立即恢复到基线

#### 3.3.3 故障与抖动的边界——必须可调、不许歧义

抖动和真故障之间存在"中间地带"（例如 6s 级超高延迟、长时间仅 1~2 个字节、连续 N 次协议错帧）。驱动的判定阈值必须 **显式配置**，而不是依赖某一层超时的副作用。

| ID | 场景 |
|---|---|
| B-01 | 达到"判中断"阈值前一刻把故障清除 → **不告警** |
| B-02 | 超过阈值 → **按 3.3.1 判为真故障** |
| B-03 | 判中断阈值可按设备 / 按协议配置；默认值要在文档中明确 |
| B-04 | 连续错帧 / 鉴权失败是否计入"中断"的策略与阈值可配且一致（所有网络型驱动行为对齐） |
| B-05 | 进入"疑似中断"状态时可读出"降级中"状态，而非直接跳到"中断" |

#### 3.3.4 抖动 + 故障混合

真实现场很少"纯抖动"或"纯故障"，通常是抖动铺底 + 某一刻真失联。

| ID | 场景 |
|---|---|
| M-01 | 先稳定抖动 120s（如 J-01 30% 丢包）→ 再注入 F-01 设备掉电 → 抖动阶段 **不告警**，掉电后在 SLA 内 **准确告警** |
| M-02 | 多个设备：一台真故障、其他只是抖动 → 故障那一台告警，其他 **不被连坐** |
| M-03 | 故障恢复期间叠加抖动 → 恢复耗时略增但仍能恢复，不反复告警/消警抖动 |

#### 3.3.5 统一验收口径（对 3.3.1 ~ 3.3.4 通用）

- **告警正确性**：真故障必告警、抖动不误告警、恢复必清除、告警内容可定位
- **SLA 明确**：每类真故障在产品规范中有明确的"最大发现时延"指标，E2E 用该值作为阈值
- **恢复自愈**：无需人工干预；恢复期间不持续刷告警 / 消警
- **资源与健康**：全流程进程级健康曲线必须满足 §3.18 基线；业务指标在真故障 / 抖动下的**期望响应**见 §3.19.3（真故障期 `xboard_device_interrupt_state` 必须置位并可定位到具体 board；抖动期该指标不应频繁翻转）
- **隔离性**：一路设备的故障与抖动 **不影响** 其他设备 / 其他驱动 / 其他北向通道

### 3.4 北向通道

> **本轮范围**：按 `architecture.md §4.3 / §4.4` 反推**代码实际落地能力**——**仅 `MQTT` 与 `NATS` 两种北向纳入功能闭环回归**；其余代码内存在的北向（IEC 61850 Server / SNMP Agent / CTCC / HNEP / FTP / remote-gRPC）本轮仅做加载冒烟，不承诺功能能力矩阵。若后续版本产品侧给出明确能力承诺文件，再把对应 `N-XXX-*` 从 `N-OTHER-SMOKE-*` 升级为独立功能段。

#### 3.4.1 MQTT（按代码事实回归）

> 代码事实：基于 mosquitto 客户端；`mosquitto_publish` 的 **QoS 始终硬编码 0、retain=false**（架构 §4.3.1 / §7.6）；topic 以 `SN` 为前缀；支持断点缓存目录、TLS、历史补发；事件通过订阅下发；`EventConfir` 当前为空实现。

| ID | 子场景 | 备注 |
|---|---|---|
| N-MQTT-01 | 实时值 publish：连接成功后按 topic 约定发布，编码与点表一致 | 冒烟必过 |
| N-MQTT-02 | 下行订阅 OnMessage：控制 / 写点 / 下发命令从 broker → DataTransit → 驱动闭环，**回执路径完整、失败有明确错误码** | 必过 |
| N-MQTT-03 | **断连缓存（仅 TF 卡 SKU 可用）**：broker 不可达时上行进入磁盘断点缓存目录；恢复后按序补发、不丢不乱序；缓存字节受上限保护、达到上限按策略丢弃（**可观测，见 3.19 C 类 `xboard_north_mqtt_breakpoint_cache_bytes`**） | **前置校验**：`xboard_storage_tf_present=1`；`df -T <cache_path>` 必须落在 TF 卡分区、**eMMC 上零字节**（配合 §3.16 WEAR-TF-02）。TF 卡缺失 SKU 下：该能力界面不可见，broker 不可达后按产品契约（内存短缓冲 / 丢弃并告警，见 §8.8）处理，**禁止任何 eMMC 落盘** |
| N-MQTT-04 | TLS：证书过期 / 主机名不匹配 / 弱加密均被拒绝；合法证书可建连（配合 3.12 SEC-02） | — |
| N-MQTT-05 | 重连：网络中断 / broker 重启 / DNS 抖动下自动重连，重连次数可观测 | — |
| N-MQTT-06 | 历史补发：开启 `m_topicPubHistory` 类路径后，恢复连接后的历史推送符合契约（条数、顺序、时间范围） | 仅在产品承诺开启此能力的 SKU 验证 |
| N-MQTT-07 | **QoS 参数回归（反向验证）**：配置传入 QoS 1 / 2 时，实际抓包 / broker 侧观察到的报文 **QoS 均 = 0、retain = false**；行为与架构 §4.3.1 已记录的"参数未生效"一致 | **回归防护**：修复前作为契约固定行为；修复后改为正向 QoS 语义验证 |
| N-MQTT-08 | `EventConfir` 空实现回归：下行事件确认请求到达后不误报成功；日志 / 指标明确反映"未实现"而非静默吞掉（架构 §4.3.1） | 回归防护 |
| N-MQTT-09 | `BlobPusherDestory` 返回值 bug 回归（架构 §7.6 反模式）：Blob 推送销毁路径下资源回收、返回值语义正确 | 回归防护 |
| N-MQTT-10 | 大消息 + 高并发：不无界堆积 / 不 OOM；队列水位与丢弃策略可观测（指向 3.19 D 类指标） | — |
| N-MQTT-11 | 热启停 / 配置热加载：启停期间不漏发、不重复发；未完成在途消息的语义明确 | — |

#### 3.4.2 NATS（按代码事实回归）

> 代码事实：基于 nats.c；**subject 硬编码为 `xboard`**（无租户隔离 / 无 queue-group）；连接采用无限重连；**只订阅值类通道，不订阅事件**（架构 §4.3.2）；无内建 request-response。

| ID | 子场景 | 备注 |
|---|---|---|
| N-NATS-01 | 值上行 publish 到 `xboard` subject，编码与点表一致；连接与认证 OK | 冒烟必过 |
| N-NATS-02 | 值下行订阅 → DataTransit → 驱动写点闭环；失败回执明确 | — |
| N-NATS-03 | 断连 / 服务端重启：无限重连生效；可观测 `reconnect_total` 递增（3.19 D 类指标） | — |
| N-NATS-04 | **多租户隔离反向验证**：同一 `xboard` subject 下多个消费者 / 多个 xboard 实例会彼此看到对方消息；"隔离"需要靠外部 ACL / 独立服务端，**不在 xboard 侧** | 契约固定行为；未来若引入 queue-group 或租户前缀，升级为正向语义 |
| N-NATS-05 | **事件下行不经 NATS 反向验证**：即便在 NATS 上往 `xboard` subject 发送事件样式消息，xboard 也不会把它当事件处理；事件通路仅走 MQTT / 内部事件库 | 回归防护 |
| N-NATS-06 | TLS / 认证：凭据错误被拒绝；合法凭据可建连 | — |
| N-NATS-07 | 高频发布下不无界堆积、不 OOM；队列水位指标可观测 | — |

#### 3.4.3 其他北向（冒烟）

> 本轮不承诺功能能力矩阵；只保证"加载 + 启停 + 基本配置解析"不破坏整机。

| ID | 子场景 |
|---|---|
| N-OTHER-SMOKE-01 | IEC 61850 Server / SNMP Agent / CTCC / HNEP / FTP / remote-gRPC 中任一启用后，进程正常启动、不崩溃、关闭它也正常 |
| N-OTHER-SMOKE-02 | 同时启用 MQTT + NATS + 1 个其他北向，单个其他北向故障不阻塞 MQTT / NATS 主通路（回归架构 §4.2 / §4.6 `DataTransit` 错误隔离） |
| N-OTHER-SMOKE-03 | 关闭某个其他北向后资源回收干净：无残留线程 / fd / 磁盘文件（配合 3.18 PROC 基线） |

#### 3.4.4 通用北向验收（对 3.4.1 ~ 3.4.3 全体适用）

- 北向下发控制 → `DataTransit` → 驱动 **回执路径完整**，失败有明确错误码（回归架构 §4.2 / §4.6）
- **单个北向故障不阻塞其他北向**（`N-DataTransit-*`，回归架构 §4.2 / §4.6）
- 反压：上行速率 >> 下游能力时，不无界堆积 / 不 OOM；**队列水位、丢弃数必须出现在 3.19 D 类指标**
- TLS / 证书异常：参见 3.12 SEC-02；不在本节单独列
- `API App` 的 REST / gRPC 在 3.7 `APP-API-*` 中覆盖，不在本节重复
- 能力矩阵：**仅对 3.4.1 MQTT 与 3.4.2 NATS 承诺**；其他北向未承诺即不测功能能力，未承诺的能力必须显式返回"不支持"而不是静默吞掉

### 3.5 Universe 驱动兼容性

对应用户输入 3：客户现场存在大量 case-by-case 定制 Universe 插件，主版本升级不得破坏之。

| ID | 场景 |
|---|---|
| U-01 | 旧版 Universe 脚本插件 **二进制未改** 在新版 xboard 加载成功 |
| U-02 | U-01 之上，点表结构未改能正常采集 |
| U-03 | Universe 回调 API 语义保持：入参 / 出参 / 错误码 / 生命周期 |
| U-04 | Universe 脚本异常（抛出 / 死循环 / OOM / 阻塞）**不拖垮主进程** |
| U-05 | Universe 插件卸载后资源完全释放（句柄 / 线程 / 内存）|
| U-06 | 多个 Universe 定制插件并存，互不干扰、互不内存踩踏 |
| U-07 | **历史版本矩阵**：至少 N-2 个客户版本全部回归 |
| U-08 | Universe 与 C++ 驱动混合部署 |

### 3.6 Drivers ABI 兼容性

对应用户输入 4：现场有 C++ 定制动态库，升级不得破坏 ABI。

| ID | 场景 |
|---|---|
| A-01 | 用旧头文件 / 旧编译器编译的客户定制 `.so` 在新版 xboard 加载成功 |
| A-02 | 驱动入口符号、虚表布局、结构体 size / offset 不变（或仅向后兼容追加）|
| A-03 | 新增字段 / 函数不破坏旧调用 |
| A-04 | `dlopen` 失败时错误清晰、不崩溃、不影响其他驱动 |
| A-05 | 若支持运行期 `dlclose`，无残留线程 / 回调（回归架构 §3.9）|
| A-06 | 宿主环境矩阵：不同 libstdc++ / glibc 版本 |
| A-07 | 第三方符号冲突检测：OpenSSL / protobuf / abseil 等多版本并存是否污染驱动 |
| A-08 | 驱动加载顺序不同 → 行为一致 |

### 3.7 应用层协同

XBoard 应用层有 collect / north / process / strategy / tsdb / api / event / watchdog 八类 app（架构 §5）。

| ID | 场景 |
|---|---|
| APP-PROC-* | process app 表达式 / 脚本正确性；异常脚本熔断；长耗时脚本不阻塞其他（回归架构 §5.5 / §5.11）|
| APP-STRATEGY-* | 策略触发、防抖、联动动作、失败重试、策略间优先级 |
| APP-TSDB-* | **三套存储**（回归架构 §5.6 "徒有其名"）各自写入 / 查询 / 保留策略；磁盘满降级 |
| APP-EVENT-* | 事件生产 → 推送 → 确认 → 清除全生命周期；事件风暴抑制；重复事件去重 |
| APP-API-* | REST / gRPC 鉴权、越权、参数校验、批量操作、幂等 |
| APP-WATCHDOG-* | **四类 watchdog 边界**（回归架构 §5.7）：杀死被守护进程后，只应有正确那一个 watchdog 拉起 / 复位，不应相互踩踏、不应形成死循环 |
| APP-LIFE-* | 单 app 启动失败不影响其他 app；所有 app 均可独立重启 |

> 说明：本节 `APP-WATCHDOG-*` 测的是**进程级 / 组件级守护职责边界**；3.17 `R-WD-*` 测的是**collect worker 线程级健康守护**。二者相关，但不互相替代。

### 3.8 实时值 & 数据一致性

| ID | 场景 |
|---|---|
| DATA-01 | `SpotValueManager` 高并发读写不丢值、不串值（回归架构 §2.7 全局锁热点）|
| DATA-02 | 批量更新的原子性：整批可见 vs 逐个可见语义明确且与文档一致 |
| DATA-03 | 死区过滤、时标策略（采集时标 vs 到达时标）可配置且生效 |
| DATA-04 | 质量位（good / bad / questionable / substituted）在链路上 **端到端一致传播** 到北向、TSDB、API |
| DATA-05 | 同一点位在 采集 / 计算 / 北向 / API / TSDB 五处读到的值在约束时间窗内一致 |
| DATA-06 | 控制下发后本地缓存值与真实回采值在 SLA 内对齐 |

### 3.9 配置与热更

| ID | 场景 |
|---|---|
| CFG-01 | 增 / 改 / 删 设备、点表、北向、应用配置后生效，且不影响无关业务 |
| CFG-02 | 非法配置被拒绝，**保留旧配置可继续工作** |
| CFG-03 | 配置版本回滚 |
| CFG-04 | 配置文件损坏 / 半写 → 启动降级，不 silent-fail |
| CFG-05 | 多来源配置优先级（环境变量 / 文件 / API / 下发）语义明确 |
| CFG-06 | 配置中包含中文路径 / 特殊字符时行为正确（回归架构 §7.6 反模式）|

### 3.10 持久化开启模式（TF 卡 SKU）：掉电恢复与数据保真

> **适用前提 & 产品契约**（依本轮确认）：
>
> 1. 持久化功能 **仅在 TF 卡存在的 SKU 上可用**。系统检测到 TF 卡后，UI 才会出现 **"历史数据存储"** 与 **"MQTT 断点续传"** 两个功能入口；TF 卡不存在时两者 **不可见 / 置灰 / 调用 API 明确返回"不支持"**。
> 2. 两类持久化数据（历史 / 告警 / 事件库 + MQTT 断点缓存）**必须只落到 TF 卡挂载点**；**严禁代偿落到 eMMC**（eMMC 主存储仍受 §3.16 WEAR-01 ≤ 5 KB/s 硬约束）。
> 3. 与 §3.16 的关系矩阵（**不互斥，但介质隔离**）：
>
>    | TF 卡 | 持久化开关 | 模式 |
>    |---|---|---|
>    | 不存在 | 灰（不可开） | §3.16 零落盘 |
>    | 存在 | 关 | §3.16 零落盘（eMMC）+ TF 卡空转 |
>    | 存在 | 开 | §3.16 零落盘（eMMC）+ §3.10 TF 卡持久化 |

#### 3.10.1 传统持久化语义（仅 TF 卡存在 + 持久化开启）

| ID | 场景 |
|---|---|
| PERS-01 | 正常重启后历史趋势 / 告警 / 事件不丢失 |
| PERS-02 | `kill -9` / 拔电后 LevelDB / SQLite / MDBX 不损坏或能自动修复 |
| PERS-03 | TF 卡满 → 降级为不落盘、运行告警、**eMMC 不代偿写入**、按保留策略回收空间后自愈 |
| PERS-04 | TF 卡只读 / 文件系统错误 → 不崩溃、产生告警、**eMMC 不代偿写入** |
| PERS-05 | 长时间运行后数据库膨胀受保留策略约束（基于 TF 卡容量年化） |
| PERS-06 | 多次异常重启后数据库不逐次劣化 |

#### 3.10.2 TF 卡存在 / 缺失 / 插拔的状态机

| ID | 场景 | 验收 |
|---|---|---|
| PERS-TF-01 | TF 卡**缺失**启动 | UI 上"历史数据存储 / MQTT 断点续传"不可见（或置灰）；API / 配置导出明确反映"不支持"；`xboard_storage_tf_present = 0`；**不应产生误告警 "TF 卡故障"**（本就没插） |
| PERS-TF-02 | TF 卡**启动时存在** | UI 出现两项功能；`xboard_storage_tf_present = 1`；`xboard_storage_tf_healthy = 1`；空转不占用 eMMC（§3.16 WEAR-01 仍通过） |
| PERS-TF-03 | **运行态拔出 TF 卡**（最危险场景） | 产生明确告警；持久化写入优雅失败并降级；**eMMC 写入速率不突破 §3.16 WEAR-01 5 KB/s 硬上限**；实时采集 / 北向 / API 不中断、不崩溃；已在途的写操作有明确最终状态（成功 / 失败 / 截断） |
| PERS-TF-04 | **运行态插入 TF 卡** | （是否允许热识别由 §8.8 产品确认；若允许）功能自动可用；若要求重启后生效，UI 必须明确提示 |
| PERS-TF-05 | TF 卡**容量满** | 告警 + 按保留策略滚动覆盖 / 停写；不 panic；不代偿 eMMC；恢复空间后自愈 |
| PERS-TF-06 | TF 卡**介质损坏 / 坏块 / 文件系统错误** | 挂载降级为只读或完全停写；明确告警；不 panic；不代偿 eMMC |
| PERS-TF-07 | TF 卡**插拔循环**（≥ 20 次）| 无句柄泄漏（§3.18 PROC-FD-02 不上涨）、无线程泄漏、无临时文件残留；`xboard_storage_tf_present` 翻转正确对应；告警不卡死 |
| PERS-TF-08 | TF 卡**替换为新卡**（旧卡取出 + 插新卡） | 不把旧卡数据写到新卡（不串数据）；不把新卡误识别为旧卡数据源；历史查询路径明确反映"数据不连续"或按产品契约处理 |
| PERS-TF-09 | TF 卡**文件系统 / 容量不符合最低要求** | 启动期拒绝启用持久化并告警（具体阈值见 §8.8） |

#### 3.10.3 介质隔离强约束（整节总开关）

- **无论 3.10.x 任何场景下**，eMMC 主存储分区写入速率必须持续满足 §3.16 WEAR-01（≤ 5 KB/s）
- **MQTT 断点续传**（§3.4.1 N-MQTT-03）的缓存文件**物理路径必须在 TF 卡挂载点下**（通过 `df -T` / `blkid` 验证物理落位，不能只看配置项）
- **历史 / 告警 / 事件库文件**物理路径必须在 TF 卡挂载点下（同上验证）
- §3.18 PROC-DISK-01a（eMMC）与 §3.18 PROC-DISK-01b（TF）独立取证，任一超标即缺陷
- §3.19 F 类 `xboard_process_disk_write_bytes_per_source` 必须带 **`backend` label**（`emmc` / `tf`），使 3.16 / 3.10 的审计可逐源 × 逐介质对账

### 3.11 并发 / 高频 / 规模压测

| ID | 场景 |
|---|---|
| PERF-01 | N 个 Modbus TCP 设备 × M 个点位 @ T 秒周期目标吞吐下 CPU / 内存稳定 |
| PERF-02 | 热路径（`SpotValueManager` 写入、`DataTransit` 路由）P99 延迟达标（回归架构 §8.2）|
| PERF-03 | 北向 MQTT 大消息并发下不无界堆积、不 OOM |
| PERF-04 | **24h / 72h 长稳**：进程级健康曲线按 §3.18 基线全部达标（CPU / RSS / 线程 / fd / socket / 累计磁盘写字节均无劣化趋势） |
| PERF-05 | **线程本体存活**：长时间运行后预期线程集合恒等于实际线程集合（强制回归架构 §2.7 / §8.1 以及 `drivers/modbus/代码分析{,2}.md` 发现的线程静默退出；业务侧判据见 §3.19 A 类 `xboard_collect_worker_expected` vs `_actual`） |
| PERF-06 | 调度器在大量超时、错帧场景下不退化（Failure 不可达时不占满线程池）|
| PERF-07 | 万点级规模首次加载、启动、首轮采集耗时可预期 |

### 3.12 安全与边界

| ID | 场景 |
|---|---|
| SEC-01 | API 鉴权关闭 / 失效时默认拒绝，无后门 |
| SEC-02 | TLS 证书校验：过期、自签、主机名不匹配、弱加密均被拒绝 |
| SEC-03 | 超大请求 / 畸形 JSON / 畸形协议帧 → 不崩溃、不死循环、不 OOM |
| SEC-04 | 路径遍历：FTP、模板加载、配置导入 |
| SEC-05 | 敏感信息（密码 / 令牌 / 密钥）不落明文日志、不在 API 回显 |
| SEC-06 | 进程以非 root 运行完全可用 |
| SEC-07 | IPC 端点（gRPC / NATS / SHM / 命名管道）**不默认暴露** 给非必要网络 / 用户 |

### 3.13 升级与兼容矩阵

| ID | 场景 |
|---|---|
| UPG-01 | 旧版本配置 / 点表被新版本原地读取 |
| UPG-02 | 新版本可读旧版本 TSDB / 事件库 / 告警库 |
| UPG-03 | 滚动升级期间对外接口不中断（如产品承诺）|
| UPG-04 | 降级回退：新版失败可回退旧版，数据不损坏 |
| UPG-05 | 跨大版本升级路径矩阵（N-2 → N）|
| UPG-06 | 升级脚本 / 迁移任务幂等、可重入 |

### 3.14 可观测性

> **职责边界**：本节只测"可观测性 **元能力**"——日志结构、指标端点本身的可用性、问题定位能力、崩溃取证。**具体指标清单与业务指标语义**由 3.19 统一定义；**进程级健康基线（CPU / RSS / 线程 / fd / 磁盘）**由 3.18 统一定义。本节避免重复列举指标名字。

| ID | 场景 |
|---|---|
| OBS-01 | 结构化日志覆盖关键事件：启动、设备上 / 下线、采集失败、告警、控制、配置变更；每条关键事件都带 **board / cmd / ts / severity** 可检索字段 |
| OBS-02 | `/metrics`（或等价）端点可用：HTTP 200、内容符合 Prometheus exposition 格式；**抓取本身不阻塞业务**（抓取期间 3.18 PROC-CPU / PROC-LATENCY 不劣化） |
| OBS-03 | **问题复现能力**：一次故障（可由 3.3.1 / 3.17 任一真故障注入）被发现时，能**仅凭日志 + 指标**（不进入容器、不 strace）定位到"哪个设备 / 哪个点位 / 何时开始 / 何时结束" |
| OBS-04 | 崩溃时生成 core / minidump 可供定位；**受 cgroup / 容器约束下仍可采集**（挂载点 / `/proc/sys/kernel/core_pattern` 协作） |
| OBS-05 | 日志轮转与保留策略生效；**默认零落盘模式下日志本身不成为 eMMC 破坏源**（回归 3.16 WEAR-S01） |
| OBS-06 | 指标基数控制：高基数 label（board_id / cmd_id）在目标规模（万点级）下 `/metrics` 响应体积 & 抓取耗时在阈值内 |
| OBS-07 | 进程重启 / 配置热更后，指标 label 语义稳定——同一含义不换名、不换 label 集合，避免告警规则失效 |

### 3.15 部署与运维

| ID | 场景 |
|---|---|
| DEP-01 | 镜像体积、启动时间在阈值内 |
| DEP-02 | 容器内路径 / 权限 / 时区正确；无硬编码中文路径 |
| DEP-03 | 资源限制（CPU / 内存 cgroup）下正常运行、优雅 OOM |
| DEP-04 | 多架构（x86_64 / arm64）镜像行为一致 |
| DEP-05 | 离线环境（无外网）部署成功 |
| DEP-06 | 宿主时区、NTP 跳变场景下行为正常（配合 3.3.2 J-09）|
| DEP-07 | **单进程是唯一支持的部署形态**：collect / process / north / api / event / tsdb 关键业务链路完整可用于单进程内 |
| DEP-08 | **多进程部署显式不支持契约**（本轮产品确认）：发行物的 Dockerfile / systemd unit / 启动脚本 / 文档都必须明确"不支持多进程"；若 E2E 检测到有人通过外部脚本拉起第二个主进程实例，**行为未定义、告警并拒绝共享配置 / 数据目录**，避免留下"看似能跑"的错觉 |
| DEP-09 | **IPC 形态窄化**：单进程内直调是唯一路径；NATS / gRPC / 共享内存等跨进程机制本轮**不作为进程间总线测试**，它们只作为"北向对外通道"（§3.4）或"调试旁路"存在，`API App` 以外路径调用这些机制被视为缺陷 |

### 3.16 默认零落盘（eMMC 主存储）& eMMC 寿命保障

**动机**：XBoard 作为工控网关大量部署在 eMMC / SD 卡介质上，出厂默认**不持久化历史数据、不持久化告警、不持久化事件**，只做实时采集与转发。此模式下任何"非必要的磁盘写入"都会直接吃掉 eMMC 的 P/E 寿命，导致现场设备无法达到 **10 年工作寿命** 的产品承诺。该节专门测"说不写就真的不要写"。

> **本节范围限定**：本节所有写入速率约束**仅指 eMMC / 主存储分区**（即被焊在板上、不可更换的介质）。
> - 可插拔 TF 卡的写入量属于 §3.10 管辖，由持久化保留策略约束，不在本节 5 KB/s 预算内
> - **即使 TF 卡存在且启用了持久化，eMMC 主存储分区仍必须满足本节全部约束**
> - 所有用例的"磁盘视角"验收必须在 `/proc/diskstats` 上按 **eMMC 对应的块设备** 单独过滤；整机 `diskstats` 总和不算数

#### 3.16.1 稳态写入上限（eMMC 主存储分区）

| ID | 场景 | 验收 |
|---|---|---|
| WEAR-01 | 默认出厂配置（历史 / 告警 / 事件 / 日志落盘全部关闭）启动后，仅运行采集 + 实时值 + 北向转发 | 稳态观察窗口内 **eMMC 主存储分区写入 < 5 KB/s**（在块设备层对 eMMC 单独计数） |
| WEAR-02 | WEAR-01 基础上，接入 **大规模点表**（万点级、秒级周期） | eMMC 写入不随点数量线性增长，仍 **< 5 KB/s** |
| WEAR-03 | WEAR-01 基础上，**高频变化**（点值持续抖动）| 不因点值变化触发任何 eMMC 落盘，仍 **< 5 KB/s** |
| WEAR-04 | 弱网故障注入期间（配合 3.3.1 真故障 + 3.3.2 抖动）| 重连 / 重试 / 告警抑制过程中不产生突发 eMMC 写入尖峰，日均速率仍 **< 5 KB/s** |
| WEAR-05 | 长稳 72h | eMMC 平均写入速率、总字节写入量在年化后满足 eMMC 厂商 TBW × 10 年预算 |
| WEAR-TF-01 | TF 卡存在且持久化开启的 SKU 在 WEAR-01~05 同样条件下运行 | eMMC **不被"污染"**——历史库 / 告警库 / 事件库 / MQTT 断点缓存 / WAL / 临时文件的物理落位必须全部在 TF 卡；eMMC 速率仍 **< 5 KB/s** |
| WEAR-TF-02 | MQTT 断点缓存目录物理路径校验（TF 卡 SKU + broker 不可达触发写入） | `df -T <cache_path>` / `blkid` 反映其位于 TF 卡挂载点；**不在 eMMC** 上产生任何缓存字节 |

#### 3.16.2 必须识别并消除的"偷偷落盘"来源

以下每一类都要单列用例，在 WEAR-01 场景下**分别监控其贡献**，任何单项超过预算都视为缺陷：

| ID | 可疑写入来源 | 期望 |
|---|---|---|
| WEAR-S01 | 日志（spdlog / 业务日志 / 第三方库 stdout）| 默认应为 **禁用文件输出** 或 **按需 / 按级别 + 轮转上限**；不应 flush 到每条 |
| WEAR-S02 | TSDB / 历史库（LevelDB / SQLite / MDBX）| **关闭或 TF 卡缺失时**完全不应在 eMMC 创建 / 写入数据文件与 WAL；**开启时**仅在 TF 卡路径下创建，eMMC 侧保持零字节 |
| WEAR-S03 | 告警库 / 事件库 | **关闭或 TF 卡缺失时**完全不在 eMMC 落盘；**开启时**仅在 TF 卡路径下落盘 |
| WEAR-S04 | 配置热更回写 | 只有用户显式修改才写，运行态缓存不得回写原配置文件 |
| WEAR-S05 | 运行时状态 / checkpoint / cache 文件 | 不应出现"周期性 touch / rewrite"的行为 |
| WEAR-S06 | 第三方库日志（OpenSSL / gRPC / mosquitto / NATS 等）| 默认不落盘，错误日志也应走统一日志通道 |
| WEAR-S07 | core / minidump / 崩溃上下文 | 仅崩溃时生成，不应周期性 dump |
| WEAR-S08 | 监控 / 指标数据自身 | Prometheus 抓取端默认不应落盘；如必须落盘需可关闭 |
| WEAR-S09 | `/tmp` / 运行时文件 | 必须挂 tmpfs 或等价内存文件系统；落在真实磁盘视为缺陷 |
| WEAR-S10 | 系统伴随写（journald / syslog / atime / 审计）| 部署规范应关闭或改为内存缓存；E2E 场景需在规范宿主镜像上测量以保证结论可复用 |

#### 3.16.3 开关语义与默认值

| ID | 场景 |
|---|---|
| WEAR-C01 | 出厂默认配置中 **历史 / 告警 / 事件 / 文件日志 全部为"关"**；API / 配置查询能直观反映 |
| WEAR-C02 | 任何持久化开关从 开→关 后，**停止后续所有写入**；已存在的文件不再增长 |
| WEAR-C03 | 关 → 开 → 关 循环切换，期间不泄漏写句柄、不残留后台 flush 线程 |
| WEAR-C04 | 配置中"默认不落盘"不可被任何隐藏子系统覆盖（任何上行下行路径、任何 app 都服从该总开关）|
| WEAR-C05 | **TF 卡缺失时持久化开关不可启用**：API / 配置 / UI 层都应拒绝；已保存的配置即使声明"启用"也不得激活任何 eMMC 写入（兜底隔离） |
| WEAR-C06 | **TF 卡拔出后正在进行的持久化立即降级**（而非排队在 eMMC 上）：§3.10 PERS-TF-03 的磁盘侧验收由本条负责 |

#### 3.16.4 验收口径

- 统一用 **稳态平均 KB/s** 和 **观察窗口内总字节数** 两个指标，而非瞬时峰值
- **双轨取证**（eMMC 主存储视角）：
  - 外部真相：§3.18 PROC-DISK-01a（eMMC 块设备层写字节 counter，从 `/proc/diskstats` 按 eMMC 过滤）
  - 业务自证：§3.19 F 类 `xboard_process_disk_write_bytes_per_source{source=..., backend=emmc}`（分源头 × eMMC counter，用于 WEAR-S* 逐源审计）
  - 两者速率差异不应大于 10%（若差异大，要么有未被分类的写源，要么计数有 bug）
- **TF 卡独立取证**（仅 TF 卡 SKU + 持久化开启时有效）：§3.18 PROC-DISK-01b 与 §3.19 F 类 `{backend=tf}` 对账；TF 卡 `{backend=tf}` 任何 source 的增长都**不能同时出现在** `{backend=emmc}`（介质隔离硬约束）
- 观察窗口 ≥ 1 小时用于回归、≥ 72 小时用于发版校验
- 任何一次回归发现写入速率 ≥ 5 KB/s，缺陷等级按硬件寿命问题处理

### 3.17 关键历史故障回归（Bug Regression Guard）

**动机**：现场已经坐实过一类"线程静默消失、对应设备不再被采集、但进程依旧存活"的故障，详见 `drivers/modbus/代码分析.md` 与 `drivers/modbus/代码分析2.md`，以及架构 §2.7 / §8.1。这些故障的共同特征是——**只有同时满足若干边界条件才会暴露，普通弱网用例触发不到**。本节把每一条边界条件翻译成"必跑 + 必过"的 E2E 场景，任何一次回归都视为阻断发布。

本节的所有用例都遵循同一个结构：

- **触发条件**：必须构造出的并发 / 时序 / 资源 / 配置状态
- **现场现象**（历史 Bug 为真时看到的样子）
- **E2E 必须验证的业务结论**（修复后必须同时成立的所有条件）

#### 3.17.1 生命周期竞态：采集进行中删除 / 更新设备

对应缺陷：`Exec()` 拿到的 `brd = command.board_.lock()` 在 Board 被删时变为 nullptr 后仍被解引用；`AbstractAgent::Reset()` 在锁外读写 `boards_` / `commnds_`，可与另一个配置线程交叉。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-LC-01 | 采集 worker 正在对 Board B 执行读指令时，北向 API 下发 **DelBoard(B)** | 不崩溃；B 的后续指令被安全跳过；其他 Board 不受影响；B 重新添加后立即恢复采集 |
| R-LC-02 | 采集进行中连续 **UpdateBoard + DelBoard** 风暴（≥ 30 次 / 分钟） | 无 core；所有预期线程仍存活；采集速率恢复到基线 |
| R-LC-03 | 多个配置线程并发发起 `Reset()`（模板热更 + 北向下发 + 调试启停同时发生） | 无数据竞争导致的迭代器失效 / UB；所有 Board 最终都"被拉起"且只拉起一次 |
| R-LC-04 | 连续 **两次快速配置变更**（第一次 Reset 刚拉起新线程，第二次立刻又把 `Deleted=true`）| 不出现"新线程进 Work() 立即 L184 退出、之后再也不拉起"的现象 |
| R-LC-05 | 配置变更导致 `boards_.size() <= 0` 的中间瞬间 | Reset 早退分支不应把后续线程丢失；当再次添加 Board 时线程正确恢复 |

#### 3.17.2 半死连接边界：Concurrency(0) 必须能唤醒阻塞的 Recv

对应缺陷：`SchedulerWorker::Concurrency(0)` 只改 `concurrency_` + `join()`，worker 卡在 `transfer.Recv(-1)` 没有任何唤醒机制，最坏等 TCP 内核超时。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-HALF-01 | 对端用 **`docker pause` / iptables DROP** 造出 TCP half-open，worker 正阻塞在长等待 Recv；此时下发 **DelBoard / 缩容 / Reset** | 在**明确 SLA 内**（秒级，不应数分钟）配置命令返回；被删 Board 的线程被正确回收 |
| R-HALF-02 | 同 R-HALF-01，但故障清除后立即 **再 AddBoard** | 新线程立即拉起并开始采集，不出现"线程数永久减少" |
| R-HALF-03 | 一个 Agent 内多 Worker，只一条链路 half-open 其他正常 | 未中招的 Worker 仍正常采集，调用 `Reset()` 不被一条慢链路拖死 |
| R-HALF-04 | Reset 期间北向下发一串操作排队 | 不出现配置命令"长时间无响应"；排队的配置按序生效 |
| R-HALF-05 | 串口链路长时间无字节 / 半插拔导致阻塞读；此时下发 **DelBoard / Reset** | 串口型驱动也必须在 SLA 内完成配置动作，不能因 `ComTransfer` 阻塞而把线程永久挂住 |

#### 3.17.3 异常传播边界：任何异常都不得杀采集线程

对应缺陷：`PingpongCommandExecutor::Exec()`、`SchedulerWorker::Work()` 内外层都没有 try/catch，一条异常就让线程整体消失。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-EXC-01 | 构造 Exec 内部抛异常（非法报文 / dynamic_cast 失败 / 下层解析异常） | 当前 cmd 失败并记录明确错误；**线程继续存活**，其他 cmd 正常调度 |
| R-EXC-02 | 构造 Board 在 Exec 执行中途失效（`board_.lock() == nullptr`） | 当前 cmd 安全跳过；线程存活；无 `std::terminate` |
| R-EXC-03 | 构造下发写指令时抛异常 | 返回明确写失败错误码；线程存活；后续读 / 写调度不乱 |
| R-EXC-04 | 批量注入随机异常 5 分钟 | 观察窗口结束后：所有预期线程仍存活、无 core、告警有收敛 |

#### 3.17.4 响应错误分类边界：位运算 / 状态码组合的语义必须正确

对应缺陷：`cmdSts & 0xf0 == kStatusResponseErr` 的运算符优先级等价 `cmdSts & 0`，使"响应错误"分支永远命中不到；以及 `kStatusLimitOut` / `kStatusCancel` 等状态复合时的语义混乱。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-ERR-01 | 模拟器返回 **合法帧格式但协议层错误**（如 Modbus 异常码 0x01~0x04、非法功能码响应） | 驱动识别为"响应错误"，不计入"发送失败"也不静默丢弃；有可区分的错误分类暴露给运维 |
| R-ERR-02 | 混入 **完全畸形响应** | 识别为"应答格式错"，与 R-ERR-01 分类可区分 |
| R-ERR-03 | 连续 N 次重试全部失败 | 达到重试上限后状态码正确反映 `LimitOut`，**并强制关闭并重建底层连接**（防止死抱旧 TCP） |
| R-ERR-04 | Cancel 语义：在 Recv 长等待期间，配置触发"可中断读" | 返回 `Cancel` 状态，Exec 干净退出当前命令；线程不退出 |

#### 3.17.5 重试耗尽后的连接处置：必须强制关闭旧连接

对应缺陷：重试超限后继续复用同一个 TCP，半死连接永不更新。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-RETRY-01 | 网络正常 → 构造单次 Recv 超时 → 恢复 | 少量重试后恢复，不扰动邻居 Board |
| R-RETRY-02 | 网络正常 → 构造 **连续** Recv 超时直至达到 retry 上限 | retry 耗尽后 **底层连接被关闭并重建**；后续对该设备的采集从"新连接"开始 |
| R-RETRY-03 | 写命令与读命令的重试策略差异显式覆盖（写命令不应无限重试以免下发多次） | 写命令在明确次数内失败即返回失败，不重复写回对端 |
| R-RETRY-04 | TCP keepalive 时长符合产品规范 | 死连接的发现时间 ≤ 产品规范值 |

#### 3.17.6 日志信息量：必须能精确定位"哪个设备没被采集到"

对应缺陷：`ComError("brd:... Send:... failed")` 的节流键是 Executor 级全局节流，现场看到的 brd 未必等于"失去线程"的 brd，难以定位。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-LOG-01 | 同 Agent 内多 Board 同时失败 | 日志 / 指标能区分到 **具体 board + 具体 cmd**，不是只打到节流命中的那一条 |
| R-LOG-02 | 手工让一个 Board 的线程/链路失效 | **在可观测通道（日志 or 指标）中立即能定位**："这个 Board 没有任何 worker 在采"，而不是凭经验猜 |
| R-LOG-03 | 大量失败场景下 | 日志总量仍受节流控制，不撑爆磁盘（同步回归 3.16 WEAR-S01）|

#### 3.17.7 "采集线程数"健康守护：进程存活但线程消失必须被发现

对应 `drivers/modbus/代码分析2.md §6 方案 C` —— 即使根因再次回潮，watchdog 层必须兜底。

> 去重说明：`3.11 PERF-05` 测的是**线程本体长时间是否存活**；本节测的是**守护机制能否发现并处理异常**。

| ID | 触发条件 | 业务验收 |
|---|---|---|
| R-WD-01 | 运行态下，**期望的采集线程总数** 可通过官方接口 / 指标查询 | §3.19 A 类 `xboard_collect_worker_expected` == `xboard_collect_worker_actual` == §3.18 PROC-THREAD-02 按线程名过滤出的实测 LWP 数 |
| R-WD-02 | 人为让某路 Worker 退出（注入 3.17.1 / 3.17.2 / 3.17.3 条件） | watchdog 在 SLA 内发现"采集线程数 < 期望"（§3.19 `xboard_watchdog_collect_thread_gap > 0`），产生明确告警 |
| R-WD-03 | R-WD-02 条件下 watchdog 按配置策略自愈（拉起 / 重启 / 降级） | 恢复后 gap = 0；告警自动清除；`xboard_watchdog_restart_total` 的增长次数与故障注入次数成比例，不陷入"反复重启抖动" |
| R-WD-04 | 长稳 72h，系统始终健康（期望线程数持续 = 实测线程数） | watchdog **不误报、不误重启、不制造额外抖动**（配合 3.11 PERF-05）；`xboard_watchdog_restart_total` 全程为 0 |

#### 3.17.8 边界条件组合（高危组合必须专测）

单条边界用例都能过，不代表组合也能过。组合测试才是这类故障的真正回归屏障。

| ID | 组合 |
|---|---|
| R-COMB-01 | 3.3.1 真故障 + 3.17.1 采集中 DelBoard + 3.17.3 异常注入 |
| R-COMB-02 | 3.3.2 抖动铺底 + 3.17.2 half-open + 3.17.4 响应错误 |
| R-COMB-03 | 3.17.1 配置风暴 + 3.17.5 重试耗尽 + 3.17.7 线程数守护 |
| R-COMB-04 | 多 Agent × 多 Worker × concurrency > 1 下同时跑 R-COMB-01/02/03（**必须覆盖 `concurrency > 1` 情形，单线程无法触发部分消失**） |

#### 3.17.9 专项验收口径（对 3.17 全节通用）

所有用例必须同时满足：

- **无 `std::terminate` / SIGABRT / core**（§3.18 PROC-CRASH-01 不触发）
- **无"进程活着但采集线程消失"**：期望线程集合恒等于实际线程集合（按 LWP / 线程名精确比对；业务侧以 §3.19 A 类 `xboard_collect_worker_expected` == `_actual` 为判据）
- **无"设备级覆盖真空"**：每一个未被删除的 Board 在任何观察时刻都至少被一个 worker 覆盖（§3.19 A 类 `xboard_collect_board_covered{board}` 恒为 1）
- **故障移除后自动恢复**，无需重启进程 / 容器
- **可观测**：至少从日志或指标中能单独定位到"哪个 Board 没有被 worker 覆盖"（R-LOG-02；依赖 §3.19.3 "真故障期指标变化期望"一行）
- **进程级健康不劣化**：全程满足 §3.18 基线（CPU / RSS / fd / 累计磁盘写字节无异常跃升）
- **显式锚点**：每条用例在报告中标注对应的 `drivers/modbus/代码分析{,2}.md` 缺陷编号 / 架构 §2.7 或 §8.1 条目；**至少阻断发版**，其中核心快测子集按第 4 / 5 节进入合入门禁

### 3.18 进程级健康基线（OS / 容器层观测）

> **职责边界**：本节定义"与业务无关、对任一场景都必须持续满足"的进程级健康判据。3.1 ~ 3.17 / 3.19 的任何场景如果涉及"资源泄漏 / 健康劣化"，都**不在各自小节重复列**，统一引用本节的 ID。

#### 3.18.1 取证口径（Where to measure）

| 层次 | 采集点 | 用途 |
|---|---|---|
| 进程级 | `/proc/<pid>/status` · `/proc/<pid>/stat` · `/proc/<pid>/fd` · `/proc/<pid>/maps` · `/proc/<pid>/task/*` | CPU 时间 / RSS / VSZ / 线程 / fd / 内存映射 |
| 进程级 I/O | `/proc/<pid>/io` · eBPF `bpftrace` | 按进程视角的累计读写字节（仅 VFS 层） |
| 块设备 | `/proc/diskstats` · `iostat -x` · cgroup `io.stat` | **eMMC / 真实介质**视角的写字节（3.16 必须用此层） |
| 容器 | `docker stats` · cgroup `cpu.stat` / `memory.stat` / `pids.current` | 资源限额下的真实占用 |
| 套接字 | `/proc/<pid>/net/tcp{,6}` · `ss -tupn` · `lsof -p` | 按协议分 socket 数 / half-open 连接检测 |
| 异常取证 | `core_pattern` · `/var/crash` · dmesg · journalctl | 崩溃 / OOM / 信号取证 |

> 测量**必须从进程外部**取证，不得依赖被测进程自己导出（业务指标由 §3.19 双轨互证）。

#### 3.18.2 基线指标与合格判据

> **阈值数值本轮用占位符**（实际值由产品 / 运维在首次基线测量后填入并版本化）。

| ID | 指标 | 取证点 | 合格判据（占位） |
|---|---|---|---|
| PROC-CPU-01 | 进程 CPU 占用率 | `top` / cgroup `cpu.stat` | 稳态 ≤ `<CPU_MAX>%`（按目标拓扑 & 目标硬件填入） |
| PROC-CPU-02 | CPU 在空闲拓扑下的漏电 | 零拓扑 10 分钟采样 | 稳态 ≤ `<CPU_IDLE_MAX>%`（应接近 0） |
| PROC-MEM-01 | RSS 稳态 | `/proc/<pid>/status` VmRSS | ≤ `<RSS_MAX_MB>` MB |
| PROC-MEM-02 | RSS 斜率（72h 长稳） | 每 5min 采样 | 斜率 ≤ `<RSS_GROWTH_MB_PER_DAY>` MB/天，且无单调递增趋势 |
| PROC-MEM-03 | VSZ 稳态 / 斜率 | VmSize | 不单调递增（防地址空间泄漏） |
| PROC-THREAD-01 | 线程总数 | `/proc/<pid>/task` | 与业务期望线程公式一致（agent 数 × worker 数 + 应用固定线程） |
| PROC-THREAD-02 | 按线程名分布 | `prctl PR_GET_NAME` / `/proc/<pid>/task/*/comm` | 每类线程数符合期望；**无"collect worker"名称下线程数下降**（回归 3.17.7） |
| PROC-THREAD-03 | 线程数斜率（长稳） | 每 5min 采样 | 无单调递增（防线程泄漏） |
| PROC-FD-01 | 打开 fd 数 | `/proc/<pid>/fd` 或 `lsof -p` | 稳态 ≤ `<FD_MAX>` |
| PROC-FD-02 | fd 斜率（长稳） | 每 5min 采样 | 无单调递增 |
| PROC-SOCK-01 | 按协议 socket 计数 | `ss -tupn` 过滤 pid | TCP / UDP / UNIX 各类数量符合拓扑；**`CLOSE_WAIT` / `FIN_WAIT2` 数长期 ≤ `<SOCK_HALF_MAX>`** |
| PROC-SOCK-02 | 半死连接检测 | TCP `state` + tx/rx bytes 快照 | 同一 tuple 连续观察窗口内 `rx_bytes` 不增长且处于 `ESTABLISHED` 时标记为半死；发现 → 3.17 R-HALF / R-RETRY 已负责收敛 |
| PROC-DISK-01a | **eMMC 主存储**写速率 | `/proc/diskstats` 按 eMMC 块设备过滤 | ≤ **5 KB/s**（与 3.16 WEAR-01 强绑定，**无条件**——即使 TF 卡存在且启用持久化也成立） |
| PROC-DISK-01b | **TF 卡**写速率（仅持久化 SKU + 启用） | `/proc/diskstats` 按 TF 卡块设备过滤 | ≤ 按保留策略 & TF 卡 TBW 年化计算的预算；TF 卡缺失 / 未启用时**恒为 0** |
| PROC-DISK-02a | **eMMC 占用斜率** | `df` / `du -sx <data_dir_on_emmc>` | **恒不单调增长**（任何模式下） |
| PROC-DISK-02b | **TF 卡占用斜率** | `df` / `du -sx <tf_mount>` | 启用持久化时按保留策略有界增长；禁用时恒不增长 |
| PROC-DISK-03 | inode 使用（两介质分别检查）| `df -i` | 不趋近上限 |
| PROC-STORAGE-01 | 介质识别完整性 | `lsblk` / `blkid` / `df -T` | 能明确区分 eMMC 主存储 vs TF 卡挂载点；与业务指标 `xboard_storage_tf_present` 一致（§3.19.2） |
| PROC-STORAGE-02 | TF 卡挂载选项合规 | `/proc/mounts` | 挂载参数与部署规范一致（如 noatime），排除"伪合规但疯狂写 atime"的情形 |
| PROC-OOM-01 | cgroup OOM 计数 | `memory.events` | 全程为 0 |
| PROC-CRASH-01 | core / minidump | `core_pattern` 落地目录 | 本轮任何用例**不得产出** core / SIGABRT |
| PROC-SIGNAL-01 | 非预期信号 | dmesg / journalctl | 无 SIGSEGV / SIGBUS / SIGILL |
| PROC-CLOCK-01 | 线程 CPU 亲和 & 优先级 | `/proc/<pid>/status` · `/proc/<pid>/sched` | 与部署规范一致；无异常高调度抖动（runqueue wait） |

#### 3.18.3 采样与判定节律

| 场景类别 | 快照节律 | 判定窗口 |
|---|---|---|
| 冒烟 / P0 合入门禁 | 基线（进入前）+ 结束快照 | 单值判定（绝对上限） |
| P1 发版前 | 每 30 s 采样 | 斜率 + 稳态均值双判 |
| P3 长稳（24h / 72h） | 每 60 s 采样 | 斜率 + P95 + 累计写字节三判 |

#### 3.18.4 专项验收（对 3.18 通用）

- 每条业务用例必须附带 **进入前快照 + 结束快照** 两份 §3.18 基线数据
- §3.18 超标本身即缺陷，**不需要另外业务症状佐证**
- 快照数据必须作为 CI 产物归档，至少保留 1 个迭代周期，便于趋势回归

### 3.19 业务 Prometheus 指标矩阵

> **定位（依 Q1 决策）**：分级矩阵。
> - **L1 核心必须**：指标缺失或语义错误即 E2E 失败；通常直接参与阻断性用例判据（例：3.17 / 3.16）
> - **L2 建议存在**：缺失告警、不阻断；用于运维诊断与趋势分析
>
> **命名统一规范**：
> - 前缀 `xboard_`；单位显式后缀（`_seconds` / `_bytes` / `_total`）
> - label 基数控制：不使用 full topic / full subject 作 label；用 `kind` 归类
> - 原则上 **一个 Counter 只对应一个业务动作**；不复用

#### 3.19.1 指标矩阵（按子系统分类）

##### A. 采集 / 调度 / Worker（强回归 3.17）

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_collect_worker_expected` | Gauge | `agent` | 配置层面"应有的 worker 数" |
| **L1** | `xboard_collect_worker_actual` | Gauge | `agent` | 当前活跃 worker 数（与 §3.18 PROC-THREAD-02 双轨互证） |
| **L1** | `xboard_collect_board_covered` | Gauge | `board_id` | 0 / 1：该 board 当前是否被 worker 覆盖（R-LOG-02 唯一判据） |
| **L1** | `xboard_device_interrupt_state` | Gauge | `board_id` | 0 正常 / 1 中断 / 2 降级；3.3.1 期必须置位 |
| **L1** | `xboard_collect_poll_failure_total` | Counter | `board`, `reason` | 采集失败计数；3.3.1 期必升、3.3.2 期必克制 |
| L2 | `xboard_collect_poll_success_total` | Counter | `board` | 采集成功计数 |
| L2 | `xboard_collect_poll_latency_seconds` | Histogram | `board` | 端到端采集 RTT |
| L2 | `xboard_collect_reconnect_total` | Counter | `board`, `reason` | 重连次数；3.17.5 必升（retry 耗尽后） |
| L2 | `xboard_collect_retry_total` | Counter | `board`, `exceeded` | 重试次数 / 是否耗尽 |
| **L1** | `xboard_driver_exception_total` | Counter | `driver`, `kind` | 驱动层异常捕获计数（3.17.3 验证 catch 生效） |
| L2 | `xboard_scheduler_concurrency` | Gauge | `agent` | 当前 concurrency 值 |
| L2 | `xboard_scheduler_reset_total` | Counter | `agent`, `reason` | Reset 次数 |
| L2 | `xboard_scheduler_reset_duration_seconds` | Histogram | `agent` | Reset 耗时（3.17.2 SLA 判据） |
| L2 | `xboard_agent_board_count` | Gauge | `agent` | 每 agent 当前 board 数 |

##### B. 值 / 数据路由（回归架构 §2.7 / §4.2）

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_spotvalue_update_total` | Counter | — | SpotValueManager 写入速率 |
| L2 | `xboard_spotvalue_lock_wait_seconds` | Histogram | — | 全局锁等待分布（架构 §2.7 热点回归） |
| **L1** | `xboard_datatransit_drop_total` | Counter | `north`, `reason` | 北向下丢弃计数（反压 / 上限） |
| L2 | `xboard_datatransit_route_total` | Counter | `north` | 路由命中 |
| L2 | `xboard_process_queue_depth` | Gauge | `queue` | 队列水位 |
| L2 | `xboard_process_queue_drop_total` | Counter | `queue`, `reason` | 队列丢弃 |

##### C. 北向（仅 MQTT + NATS，依 Q3 决策）

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_north_mqtt_connected` | Gauge | `client` | 0 / 1 MQTT 连接状态 |
| **L1** | `xboard_north_mqtt_publish_total` | Counter | `topic_kind` | 按 topic 种类（realtime / event / history / blob）发布计数 |
| **L1** | `xboard_north_mqtt_publish_failure_total` | Counter | `reason` | 发布失败 |
| **L1** | `xboard_north_mqtt_breakpoint_cache_bytes` | Gauge | — | **断点缓存磁盘字节**；3.16 eMMC 预算要求有上限 |
| L2 | `xboard_north_mqtt_publish_qos` | Gauge | `topic_kind` | 当前实际使用的 QoS（N-MQTT-07 契约：全为 0） |
| L2 | `xboard_north_mqtt_subscribe_message_total` | Counter | `kind` | 下行订阅消息 |
| L2 | `xboard_north_mqtt_reconnect_total` | Counter | `reason` | 重连次数 |
| L2 | `xboard_north_mqtt_history_backfill_total` | Counter | — | 历史补发条数 |
| **L1** | `xboard_north_nats_connected` | Gauge | — | 0 / 1 NATS 连接状态 |
| **L1** | `xboard_north_nats_publish_total` | Counter | — | 发布计数（subject 硬编码 `xboard`，无 label 展开） |
| **L1** | `xboard_north_nats_publish_failure_total` | Counter | `reason` | 发布失败 |
| L2 | `xboard_north_nats_reconnect_total` | Counter | `reason` | 重连次数 |
| L2 | `xboard_north_nats_subscribe_message_total` | Counter | `kind` | 下行订阅消息（`kind=event` 恒为 0，对应 N-NATS-05 反向契约） |

> 其他北向不在本轮指标矩阵范围（依 Q3）；若要纳入需先按 N-OTHER-SMOKE-* 产出能力承诺再补。

##### D. 应用与治理

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_watchdog_collect_thread_gap` | Gauge | `agent` | `expected - actual`；> 0 即线程消失（3.17.7 唯一判据） |
| L2 | `xboard_watchdog_restart_total` | Counter | `target` | watchdog 触发的重启次数 |
| L2 | `xboard_app_start_total` / `_stop_total` / `_restart_total` | Counter | `app` | 应用生命周期计数 |
| L2 | `xboard_event_produce_total` / `_dispatch_total` | Counter | `severity` | 事件入队 / 出队速率 |
| L2 | `xboard_event_dedup_total` | Counter | — | 去重命中数（3.7 APP-EVENT-* 风暴抑制判据） |

##### E. 存储 & TF 卡（持久化 SKU 相关）

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_storage_tf_present` | Gauge | — | 0 / 1：TF 卡是否被识别（PERS-TF-01~04 的状态机判据） |
| **L1** | `xboard_storage_tf_healthy` | Gauge | — | 0 异常（满 / 只读 / 坏块 / 未挂载） / 1 健康 |
| **L1** | `xboard_persistence_enabled` | Gauge | `feature` | 0 / 1；feature ∈ `history / mqtt_breakpoint`；**TF 卡缺失时恒为 0**（对应 §3.16 WEAR-C05） |
| L2 | `xboard_storage_tf_free_bytes` | Gauge | — | TF 卡剩余字节 |
| L2 | `xboard_storage_tf_total_bytes` | Gauge | — | TF 卡总字节 |
| L2 | `xboard_tsdb_write_total` / `_write_failure_total` | Counter | `engine` | 三套 TSDB 各自写入（回归架构 §5.6） |
| L2 | `xboard_tsdb_write_bytes_total` | Counter | `engine` | 写字节累计（与 3.18 PROC-DISK-01b 对账） |
| L2 | `xboard_event_db_write_total` | Counter | — | 事件库写入 |
| L2 | `xboard_disk_usage_bytes` / `_free_bytes` | Gauge | `path`, `backend` | 磁盘占用；backend ∈ `emmc / tf` |

##### F. 磁盘预算（3.16 / 3.10 介质隔离）

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| **L1** | `xboard_process_disk_write_bytes_per_source` | Counter | `source`, `backend` | 分源头 × 分介质累计写字节；source ∈ `log / tsdb / event / cfg / cache / mqtt_cache / north_other / third_party / other`；backend ∈ `emmc / tf`；**WEAR-S* 逐源审计 + 3.10 介质隔离的唯一判据**。验收规则：`{backend=emmc}` 任何非白名单 source 恒为零增长；`{backend=tf}` 仅当持久化开启时允许增长 |

##### G. 元能力

| 级别 | 指标 | 类型 | Labels | 语义 |
|---|---|---|---|---|
| L2 | `xboard_build_info` | Gauge(1) | `version`, `commit`, `branch` | 构建标识 |
| L2 | `xboard_start_time_seconds` | Gauge | — | 进程启动时刻 |
| L2 | `xboard_metrics_scrape_duration_seconds` | Gauge | — | 自抓取耗时（OBS-02 判据） |

#### 3.19.2 指标 × 场景 因果预期（核心场景在指标上应该看到什么）

| 场景 | 必须动的指标 | 必须不动的指标 |
|---|---|---|
| 3.3.1 真故障（F-*） | `xboard_device_interrupt_state{该 board}` → 1；`xboard_collect_poll_failure_total{该 board}` 持续增长；`xboard_collect_reconnect_total{该 board}` 增长 | 其他 board 的同名指标；`xboard_collect_worker_gap` 不应出现 > 0 |
| 3.3.2 抖动（J-*） | `xboard_collect_poll_failure_total` 略增后回落 | `xboard_device_interrupt_state` 翻转次数 ≤ 阈值；不应产生告警 |
| 3.17.1 生命周期竞态 | `xboard_scheduler_reset_total` 增长；`xboard_driver_exception_total{kind=lifecycle}` 可能增长 | `xboard_watchdog_collect_thread_gap` **全程为 0**；`PROC-CRASH-01` 不触发 |
| 3.17.2 half-open | `xboard_scheduler_reset_duration_seconds` 有新样本且**在 SLA 内** | `xboard_watchdog_collect_thread_gap` 不应长期 > 0 |
| 3.17.3 异常传播 | `xboard_driver_exception_total` 增长 | `xboard_collect_worker_actual` **不掉**；`PROC-THREAD-02` 不掉 |
| 3.17.5 retry 耗尽 | `xboard_collect_retry_total{exceeded=1}` 增长；`xboard_collect_reconnect_total` 紧随其后增长 | — |
| 3.17.7 watchdog | 注入后 `xboard_watchdog_collect_thread_gap > 0` → 自愈后归 0；`xboard_watchdog_restart_total` 有限增长 | 72h 稳态期间 gap 持续为 0、restart_total 不增 |
| 3.16 零落盘 | — | `xboard_process_disk_write_bytes_per_source{backend=emmc, source!=whitelist}` **不应有非零增长**；`PROC-DISK-01a` 全程 ≤ 5 KB/s |
| 3.4 MQTT 断连（TF 卡 SKU） | `xboard_north_mqtt_connected` → 0；`xboard_north_mqtt_reconnect_total` 增；`xboard_north_mqtt_breakpoint_cache_bytes` 可能增长但 ≤ 上限；`xboard_process_disk_write_bytes_per_source{backend=tf, source=mqtt_cache}` 增长 | 恢复后缓存字节应回落；`{backend=emmc, source=mqtt_cache}` 恒为 0（WEAR-TF-02 判据） |
| 3.4 MQTT 断连（无 TF 卡 SKU） | `xboard_north_mqtt_connected` → 0；`xboard_north_mqtt_reconnect_total` 增 | `xboard_north_mqtt_breakpoint_cache_bytes` 恒为 0；`{backend=emmc, source=mqtt_cache}` 恒为 0 |
| 3.4 NATS 事件反向 | — | `xboard_north_nats_subscribe_message_total{kind=event}` 恒为 0 |
| 3.10 PERS-TF-02 TF 卡启动时在 | `xboard_storage_tf_present` → 1；`xboard_storage_tf_healthy` → 1 | `xboard_persistence_enabled` 按用户配置决定；未配置持久化时该指标为 0、介质 counter 不增 |
| 3.10 PERS-TF-03 运行态拔卡 | `xboard_storage_tf_present` → 0；`xboard_storage_tf_healthy` → 0；持久化相关写失败计数增长 | `xboard_process_disk_write_bytes_per_source{backend=emmc}` **绝不代偿增长**；`xboard_persistence_enabled` 自动置 0 |
| 3.10 PERS-TF-05 TF 卡满 | `xboard_storage_tf_free_bytes` 降至阈值；`xboard_storage_tf_healthy` 可降为 0；相应告警 | eMMC 侧 counter 不代偿；实时采集 / 北向 counter 不退化 |

#### 3.19.3 元能力专项验收

| ID | 场景 |
|---|---|
| MET-META-01 | `/metrics` 端点返回合法 exposition 格式；抓取间隔内不会被 OOM 或阻塞（配合 OBS-02） |
| MET-META-02 | L1 指标全部存在：缺失任一视为 E2E 失败（配合 Q1 决策） |
| MET-META-03 | L2 指标缺失产生告警但不阻断 |
| MET-META-04 | label 基数不爆炸：在目标规模下 `/metrics` 响应行数 ≤ `<LINES_MAX>` |
| MET-META-05 | 重启 / 热更后指标名、label 集合语义稳定（配合 OBS-07） |
| MET-META-06 | Counter 不回退：进程存续期间 L1 全部 Counter 单调不减 |
| MET-META-07 | 指标与真相双轨互证：A 类 `_actual` 与 §3.18 PROC-THREAD 同步；F 类 per-source `{backend=emmc}` 汇总与 §3.18 PROC-DISK-01a 速率差异 ≤ 10%，`{backend=tf}` 汇总与 PROC-DISK-01b 同样 ≤ 10%；E 类 `xboard_storage_tf_present` 与 §3.18 PROC-STORAGE-01 识别结果一致 |

---

## 4. 场景优先级矩阵

> 说明：**优先级**表示业务阻断性，**不直接等于执行频率**。哪些场景进合入门禁、哪些进夜测 / 周测 / 发版门禁，由第 5 节定义。

| 优先级 | 含义 | 包含范围 |
|---|---|---|
| **P0** | 阻断发布 / 必须有快测门禁子集 | 3.1 全部 · 3.2 每种驱动核心正向闭环 · 3.5 / 3.6 兼容性最小集 · 3.7 watchdog 基本边界 · 3.8 DATA-01 / DATA-05 · **3.17 核心快测子集**（`R-LC-01 / R-LC-04 / R-HALF-01 / R-EXC-01 / R-ERR-03 / R-RETRY-02`） · **3.18 进入前/结束快照（全部 P0 用例强制附带）** · **3.19 L1 指标存在性（MET-META-02）** |
| **P1** | 必须跟随版本 | 3.3.1 真故障全部 · 3.3.2 抖动全部 · **3.4.1 MQTT 全部 N-MQTT-01~11** · **3.4.2 NATS 全部 N-NATS-01~07** · 3.4.3 N-OTHER-SMOKE-* · 3.8 全量 · **3.10 TF 卡关键安全子集**（`PERS-TF-01 / PERS-TF-02 / PERS-TF-03 / PERS-TF-05` + `PERS-01 / PERS-02`）· 3.11 PERF-01 / PERF-02 基线 · 3.14 OBS-01 / OBS-04 · **3.15 DEP-07（单进程唯一形态）** · **3.16 WEAR-01 / WEAR-C01 / WEAR-TF-01 / WEAR-TF-02 / WEAR-C05 / WEAR-C06**（eMMC 寿命红线 + 介质隔离红线）· 3.17 其余定向回归 · **3.18 基线绝对上限判定** · **3.19 L1 指标因果预期（3.19.2 核心行）** |
| **P2** | 里程碑跟随 | 3.2.3 点表 / 模板 / CMDB 兼容性 · 3.7 应用层深度 · 3.9 配置 · **3.10 PERS-03~06 + PERS-TF-04 / 06 / 07 / 08 / 09**（持久化深度 + TF 卡边界） · 3.13 升级矩阵 · **3.15 DEP-08（多进程不支持契约）+ DEP-09（IPC 窄化）** · 3.3.3 边界判定 · 3.3.4 混合场景 · 3.14 OBS-06 / OBS-07 · 3.16 WEAR-02 / WEAR-03 / WEAR-S* 分项审计 · **3.19 L2 指标语义与基数（MET-META-04/05/06）** |
| **P3** | 周期 / 长测 | 3.11 PERF-04 72h · 3.12 安全全量 · 3.15 多架构 & 离线 · 3.5 U-07 历史矩阵全量 · **3.16 WEAR-05 72h 写入预算** · 3.17 R-WD-04 · **3.18 长稳斜率判定（72h）** · **3.19 MET-META-06 Counter 单调性长测** |

---

## 5. CI 集成要求

只描述对 CI 的 **期望**，不规定实现：

- CI 产物发布后，应能自动进入容器执行 **L0 + L1 精简集 + P0 快测子集**（即 3.1 全部 + 3.2 每驱动至少 1 个代表用例 + 4 节中列明的 3.17 核心快测子集）
- **P0 快测子集**失败必须阻止合入主干；其余高成本场景失败必须阻止发版
- 每日 / 每夜批次执行 P1 全量、P2 采样；其中包含 3.17 其余定向回归
- 每周 / 每迭代执行 P3 长稳与兼容矩阵（含 72h 写入预算、watchdog 不误报长测）
- **每条用例都必须归档 §3.18 进入前 / 结束快照（CPU / RSS / 线程 / fd / socket / 累计磁盘写字节）与 §3.19 `/metrics` 快照**；长稳类 P3 额外归档时序采样曲线
- **§3.19 L1 指标缺失** 等同于 §3.17 失败，阻止合入主干
- 任何一条用例产生的 core / 告警 / 异常日志都应作为产物归档
- 失败用例必须附带足以单独复现的日志、点表、配置、pcap（如有）

---

## 6. 每条用例统一的验收条目

每条场景落地为用例时，必须明确以下 5 项，且均用 **业务语言** 描述、不出现实现细节：

1. **前置条件**：设备 / 点表 / 模拟器参数 / 系统资源约束
2. **操作步骤**：按业务动作描述，例如"新增 1 个 modbus_tcp 设备并启动采集"
3. **预期结果**：值 / 状态 / 告警 / 日志 / 指标的正向预期
4. **反向验证**：**不应** 发生什么（误告警、误切换、崩溃、内存泄漏、线程消失）
5. **观察窗口与 SLA**：秒级 / 分钟级 / 小时级的时间窗，以及该窗内的量化阈值

---

## 7. 架构已识别问题的回归锚点

为防止 `architecture.md` 列出的缺陷"文档上修了、代码上没修"，下列条目必须以 **失败 → 修复 → 永不回归** 的方式落入强制用例集：

| 架构章节 | 已识别问题 | 必须覆盖的 E2E 场景 |
|---|---|---|
| §2.7 / §8.1 | 采集线程静默退出、`PingpongCommandExecutor` / `SchedulerWorker` 未捕获异常 | 3.3.1 真故障全量 + 3.3.2 抖动全量 + 3.3.4 混合 + 3.11 PERF-05 + **3.17 全部（强回归）** |
| `drivers/modbus/代码分析.md` / `代码分析2.md`（G-1 / G-2 / G-3 / Reset race / 位运算 / keepalive / 节流日志） | 现场已坐实的"线程消失不拉起 / 部分 Board 无采集 / Send failed 日志节流失真" | 3.17.1（生命周期竞态） + 3.17.2（half-open 唤醒） + 3.17.3（异常不杀线程） + 3.17.4（响应错误分类） + 3.17.5（重试后关连接） + 3.17.6（日志定位性） + 3.17.7（线程数守护） + 3.17.8（组合） |
| §2.7 / §8.2 | `SpotValueManager` 全局锁、批量写非原子 | 3.8 DATA-01 / DATA-02 + 3.11 PERF-02 |
| §3.4 | 104 / 104new 两套并存 | 3.2 S-COL-104-* |
| §3.8 / §3.9 | 驱动插件加载 / 卸载安全性、ABI | 3.5 全部 + 3.6 全部 |
| §4.2 / §4.6 | `DataTransit` 路由与错误隔离、事件确认未实现、MQTT QoS 语义不实、`BlobPusherDestory` 返回值 bug | 3.4.4 通用北向验收 + 3.4.1 N-MQTT-07 / 08 / 09 + 3.4.2 N-NATS-04 / 05 |
| §4.3（NATS / MQTT 代码事实） | NATS subject 硬编码、无 queue-group、不订阅事件；MQTT QoS 参数恒为 0 | 3.4.1 N-MQTT-07 + 3.4.2 N-NATS-04 / 05（作为契约反向回归） |
| §5.6 | TSDB "三套存储"的一致性与取舍 | 3.7 APP-TSDB-* |
| §5.7 | 四类 watchdog 职责不清 | 3.7 APP-WATCHDOG-* |
| §5.2 / §5.9 / §5.11 | 应用生命周期 / 配置 / 进程治理；**多进程显式不承诺**（本轮产品确认，§8.6） | 3.7 APP-LIFE-* + 3.9 全部 + 3.15 DEP-07（唯一支持形态）+ DEP-08（不支持契约回归）+ DEP-09（IPC 窄化） |
| §6.3 / §6.5 / §8.4 A10 | `BoardInfo` 无 schema 版本、CMDB / Excel 列约定脆弱 | 3.2.3 S-MODEL-* + 3.13 UPG-01 |
| §6.9 | 共享基础设施（iotransfer / CMDB / 错误码） | 3.8 全量 + 3.14 OBS-03 |
| §6.2 / §6.9 | `ComTransfer` / `VirtualTransfer` 的 cancel / `len==0` 语义与 TCP/UDP 不一致 | 3.3 F-03 / J-08 + 3.17 R-HALF-05 |
| §7.6 | 全局反模式（中文路径、detach 线程、过时依赖、symbol 冲突等） | 3.6 A-07 + 3.9 CFG-06 + 3.15 DEP-02 + 3.12 SEC-07 |
| — | **硬件寿命承诺：默认零落盘下 eMMC 10 年工作寿命** | 3.16 全部（WEAR-01 红线 + WEAR-S* 逐源审计 + WEAR-C* 开关语义 + WEAR-05 72h 预算 + WEAR-TF-01/02 介质隔离）+ 3.18 PROC-DISK-01a + 3.19 F 类 `xboard_process_disk_write_bytes_per_source{backend=emmc}` 双轨互证 |
| — | **TF 卡 SKU 介质隔离承诺**：持久化 / MQTT 断点续传只落 TF 卡，不污染 eMMC，可插拔安全 | 3.10 PERS-TF-01~09 + 3.16 WEAR-TF-01/02 + 3.16 WEAR-C05/C06 + 3.18 PROC-DISK-01b + PROC-STORAGE-01/02 + 3.19 E 类 TF 指标 + 3.19 F 类 backend label + 3.4.1 N-MQTT-03 前置校验 |
| — | **进程级健康基线（与业务无关的资源守卫）** | 3.18 全部 — 作为所有业务用例强制附带的进入前 / 结束快照；冒烟 / P1 / P3 各自采用 3.18.3 的不同判定节律 |
| — | **业务指标可观测性（Prometheus 契约）** | 3.19 全部 — L1 指标缺失即阻断；L1 指标因果预期（3.19.2）作为 3.3 / 3.16 / 3.17 的指标级判据；L2 指标作为运维诊断支撑 |

> 任何一次发版，以上锚点对应的用例结果 **必须全部为 PASS**，不允许"带病通过"。

---

## 8. 待产品 / 架构输入清单（Open Inputs）

以下占位项必须由产品 / 架构 / SRE 在首次跑通本方案前给出明确数值或契约，否则相关用例无法作硬判定。建议把结果连同 `architecture.md` 一起进入版本控制。

### 8.1 §3.18 进程级健康基线阈值（占位符需填数）

| 占位符 | 含义 | 由谁给 |
|---|---|---|
| `<CPU_MAX>%` | 目标拓扑 & 目标硬件下稳态 CPU 上限 | 产品 + SRE |
| `<CPU_IDLE_MAX>%` | 零拓扑下空转 CPU 上限（期望 ≈ 0） | SRE |
| `<RSS_MAX_MB>` | 目标拓扑下 RSS 上限 | 产品 + SRE |
| `<RSS_GROWTH_MB_PER_DAY>` | 72h 长稳中可接受的 RSS 斜率 | SRE（首次基线后版本化） |
| `<FD_MAX>` | 稳态 fd 上限 | SRE |
| `<SOCK_HALF_MAX>` | `CLOSE_WAIT` / `FIN_WAIT2` 长期允许的最大条数 | SRE |
| 长稳采样频率 | §3.18.3 中 P1 / P3 采样频率是否合适 | SRE |

> 取值建议方式（依 Q2 决策）：先跑一轮稳态测量→把结果作为初始基线→后续以"相对基线不劣化 X%"为判据。

### 8.2 §3.19 指标分级裁剪（按 Q1 分级后仍需确认）

- **L1 指标**目前共 17 项，是否全部保留为"缺失即 E2E 失败"？若研发短期无法补齐某项，哪些可以降级为 L2（并明示 TODO 时间线）？
- L2 指标中是否有**必须升级为 L1** 的（例：`spotvalue_lock_wait_seconds` 作为架构 §2.7 的回归哨兵可能更合适提到 L1）？
- 是否需要按 SKU / 产品形态做不同 L1 集合（例：不开启持久化的 SKU 可豁免 E 类所有指标）？

### 8.3 §3.4 北向能力真相表（依 Q3 仅 MQTT + NATS）

- MQTT `m_topicPubHistory` 路径在当前发行版里默认开 / 关？N-MQTT-06 是否要做多 SKU 矩阵？
- MQTT `EventConfir` 修复时间线？修复前 N-MQTT-08 作"契约回归"，修复后应切换为正向功能用例——何时切？
- NATS 是否计划引入 `queue-group` / subject 前缀？若计划中，N-NATS-04 / 05 的"反向契约"生命周期如何管理？
- 其他北向（61850 / SNMP / CTCC / HNEP / FTP / remote-gRPC）**是否有任何一个已经有对外功能承诺**？若有，应从 3.4.3 升级为独立功能段并补 L1 指标。

### 8.4 真故障 / 抖动的 SLA（§3.3 必填）

- 每一类真故障（F-01 ~ F-09）的"最大发现时延"目标值（秒级 / 10 秒级）
- 抖动类（J-01 ~ J-09）的"允许短暂失败率"容忍值
- 3.3.3 边界判定的阈值（多长时间的断连被判为"真故障"而非"抖动"）

### 8.5 兼容矩阵规模（§3.5 / §3.13）

- Universe `U-07` 的 "N-2" 具体对应哪些客户版本号
- `UPG-05` 跨大版本升级的最远跨度

### 8.6 多进程 / IPC（§3.15 DEP-07 / 08 / 09）—— 已关闭

- **本轮产品确认：不承诺多进程部署**。E2E 中：
  - `DEP-07` 作为唯一支持形态的闭环验证
  - `DEP-08` 作为"不支持契约"回归（外部脚本拉起第二进程时必须有明确告警 / 拒绝共享目录）
  - `DEP-09` 明确 IPC 窄化（NATS / gRPC / 共享内存仅作为北向通道或调试旁路，不作为进程间总线）
- 后续版本若改口径，需同步把 `DEP-08` 从"不支持契约"升级为"正向语义"用例。

### 8.7 Watchdog 自愈策略（§3.17 R-WD-03）

- 生产环境默认策略是"拉起 / 重启整进程 / 降级运行"哪一种？
- 是否允许 E2E 侧覆盖此策略以便验证全部分支？

### 8.8 TF 卡 SKU 契约（§3.10 / §3.4.1 / §3.16）

本轮产品确认：**持久化能力绑定 TF 卡存在** —— UI 在检测到 TF 卡后才暴露"历史数据存储"与"MQTT 断点续传"两个功能入口。以下需产品 / 硬件 / SRE 明确：

| 占位 / 契约 | 含义 | 由谁给 |
|---|---|---|
| 检测时机 | 仅启动时检测 / 运行时热识别 / 两者皆支持？（影响 PERS-TF-04 是否需要重启提示） | 产品 + 固件 |
| TF 卡最低容量 / 文件系统 | 多小容量拒绝启用（PERS-TF-09）；文件系统要求（ext4 / exFAT / f2fs）及挂载参数（如 noatime） | 硬件 + SRE |
| 损坏降级策略 | 损坏时是"只读"还是"完全停写"；**必须显式禁止代偿写入 eMMC**（3.10.3 总约束） | 产品 + 架构 |
| 两功能独立性 | "历史数据存储"与"MQTT 断点续传"是否可独立开 / 关？对应的 `xboard_persistence_enabled{feature=...}` label 是否两者齐全 | 产品 |
| 保留策略 & 年化预算 | TF 卡上数据库的最大容量、保留天数、轮转策略；年化 TBW 预算（与 §3.18 PROC-DISK-01b 阈值强相关） | 产品 + 硬件 |
| 无 TF 卡 SKU 下 MQTT 断连行为 | broker 不可达时是"内存短缓冲 + 满丢弃 + 告警"还是"立即丢弃 + 告警"？（N-MQTT-03 反向分支的具体契约） | 产品 |
| TF 卡替换（PERS-TF-08） | 是否允许"换卡"？换卡后历史数据视为新库 / 拒绝混用 / 有提示？ | 产品 |
| TF 卡挂载点路径 | 固定路径（如 `/mnt/tfcard/xboard/`）；E2E 需要此路径用于 `df -T` / `blkid` 物理落位校验 | 架构 + 部署规范 |

> 本节是**活文档**。每轮版本闭环前检查：占位符是否已被具体数值替换；契约类反向用例（N-MQTT-07 / N-NATS-04/05 / N-MQTT-08 / DEP-08）是否需要从"反向契约"升级为"正向语义"。

---

## 9. 评审质询清单（Open Questions for Product Review）

> **用法**：本节是 §8 的"口语化评审版"。拿本方案初版去评审时，按本节顺序逼产品 / 架构 / 硬件出答案；得到答案后，把结论回填到 §8 对应条目并版本化。
>
> **约定**：每个问题都标注 (`→ §8.x`) 指明回填位置；**Tier A = 答完才能写死用例**；**Tier B = 能力 / 规模 / 时间线**；**Tier C = SRE 自己跑基线**。

### 9.1 Tier A：必须在首版用例评审前答清

#### 9.1.1 TF 卡 SKU 契约 8 连问（→ §8.8）

| # | 问题 | 回填位置 |
|---|---|---|
| A-TF-1 | TF 卡只在上电启动时检测一次，还是支持运行态热识别？ | §8.8 "检测时机" |
| A-TF-2 | 低于多少容量拒绝启用？强制哪种文件系统？挂载参数（`noatime` 等）由谁保证？ | §8.8 "最低容量 / 文件系统" |
| A-TF-3 | 损坏时是降级为只读、还是完全停写？**是否确认绝不代偿写入 eMMC**？ | §8.8 "损坏降级策略" |
| A-TF-4 | UI 上"历史数据存储"和"MQTT 断点续传"是**一个总开关**还是**两个独立开关**？ | §8.8 "两功能独立性" |
| A-TF-5 | TF 卡上数据库最大容量、保留天数、轮转策略、年化 TBW 预算是多少？ | §8.8 "保留策略 & 年化预算" |
| A-TF-6 | 无 TF 卡 SKU 下 broker 不可达时：内存短缓冲 + 满丢弃 + 告警？还是立即丢弃 + 告警？ | §8.8 "无 TF 卡 SKU 下 MQTT 断连行为" |
| A-TF-7 | 运行态换卡允不允许？换卡后历史数据视为新库 / 拒绝混用 / 有提示？ | §8.8 "TF 卡替换" |
| A-TF-8 | TF 卡挂载点固定路径是什么？由谁保证（安装脚本 / OS 层 / 固件）？ | §8.8 "挂载点路径" |
| A-TF-9（隐含） | TF 卡从"在 + 持久化开启"变成"缺失"瞬间，**已在队列中的待落盘数据**去向？（丢 / 内存等卡 / 静默丢 / 告警丢） | §8.8 新增条目 |

> 评审时建议用这 5 个"反问"逼出答案，防止产品打太极：
>
> - "TF 卡拔出后 5 秒内，eMMC 上会不会多出 1 个字节？"（→ 拔卡降级路径）
> - "用户把一张坏卡插进去，界面要不要出现那两个功能入口？"（→ `healthy=0` 时的可见性）
> - "用户第一天装 8G 卡，第二天换 32G 卡，查历史趋势看得到前一天吗？"（→ 换卡语义）
> - "broker 断连 3 天，TF 卡写满后 MQTT 缓存怎么办？"（→ 满卡 × MQTT 叠加）
> - "我们声明不支持多进程，客户自己用 docker-compose 起两个实例共享 `/data`，我们兜不兜底？"（→ DEP-08 的拒绝机制）

#### 9.1.2 真故障 / 抖动 SLA（→ §8.4）

| # | 问题 | 回填位置 |
|---|---|---|
| A-SLA-1 | F-01 ~ F-09 每一类真故障的"最大发现时延"目标？（秒级 / 10 秒级 / 分钟级） | §8.4 SLA 表 |
| A-SLA-2 | J-01 ~ J-09 抖动允许的短暂失败率 / 最长短暂中断？ | §8.4 容忍值 |
| A-SLA-3 | 3.3.3 边界判定：多长断连被判为"真故障"（30 秒 / 3 个心跳 / 其他）？ | §8.4 边界阈值 |

#### 9.1.3 Watchdog 自愈策略（→ §8.7）

| # | 问题 | 回填位置 |
|---|---|---|
| A-WD-1 | 生产默认策略：拉起 / 重启整进程 / 降级运行 哪一种？ | §8.7 策略 |
| A-WD-2 | 允不允许 E2E 临时切到其他分支做覆盖验证？（决定 3.17 `R-WD-03` 是否需要多策略矩阵） | §8.7 验证许可 |

### 9.2 Tier B：能力 / 规模 / 时间线类（→ §8.2 / §8.3 / §8.5）

| # | 问题 | 回填位置 |
|---|---|---|
| B-MQTT-1 | `m_topicPubHistory` 路径在哪些 SKU 默认开？`N-MQTT-06` 是否要跑多 SKU 矩阵？ | §8.3 MQTT |
| B-MQTT-2 | `EventConfir` 空实现的修复时间线？修复后 `N-MQTT-08` 需要从"反向契约"切成正向功能用例 | §8.3 MQTT |
| B-NATS-1 | 是否计划引入 NATS `queue-group` 或 subject 前缀多租户？`N-NATS-04 / 05` 反向契约的生命周期？ | §8.3 NATS |
| B-NORTH-1 | 其他北向（61850 / SNMP / CTCC / HNEP / FTP / remote-gRPC）有无已对外的功能承诺？若有，需升级对应 `N-OTHER-SMOKE-*` | §8.3 其他北向 |
| B-UNIV-1 | `U-07` 的 "N-2" 具体对应哪些客户版本号？ | §8.5 |
| B-UPG-1 | `UPG-05` 跨大版本升级的最远跨度是多少？ | §8.5 |
| B-MET-1 | §3.19 共 **17 项 L1 指标**，跟研发对齐三列：**(a) 现成**；**(b) 一个迭代内补齐**；**(c) 短期补不齐需降级为 L2 + TODO 时间线** | §8.2 |

> **B-MET-1 建议在评审现场就过一遍**，否则首次 CI 会因为 L1 缺失集中告警，节奏直接被带乱。

### 9.3 Tier C：SRE 自行跑基线（不需要评审，只需一次稳态测量）

| # | 动作 | 回填位置 |
|---|---|---|
| C-1 | 首次跑通 `3.1` + `3.3.2 抖动` + `PERF-01` 并采样 §3.18 进程级指标，得到 `<CPU_MAX>% / <RSS_MAX_MB> / <FD_MAX> / <SOCK_HALF_MAX> / <RSS_GROWTH_MB_PER_DAY>` 首版基线 | §8.1 |
| C-2 | 首次跑通 72h `WEAR-05`，把 eMMC 与 TF 卡实际日均字节写入量回填为 `PROC-DISK-01a/01b` 的硬阈值依据 | §8.1 + §8.8 |

### 9.4 评审输出物（必须产出）

评审会结束后，本方案作者需要做**且仅做**以下回填动作（防止"会开完但没人改文档"）：

1. §8.8 TF 卡契约表中的每个"占位 / 契约"列都必须有明确答案（或明确"本周期内不定，降级为 Tier B 跟踪"）
2. §8.4 SLA 数值必须有**至少一组数字**进入文档
3. §8.7 Watchdog 策略必须有明确主干策略
4. §8.2 L1 指标清单必须有（a）(b)(c) 三列分类结果
5. §9.1 ~ §9.3 每一行**在评审纪要里留一句结论**（即便结论是"下周期再议"）
6. 本节（§9）在回填完成后标注 "本轮评审已 close" + 版本号，作为历史留痕；下一轮再开新版。

> §9 是活议题清单，每次评审闭环后冻结一版、下次再开新的。**不应出现"永远在 open 状态"的条目**——任何一个 open 超过 2 个版本周期的问题，自动升级为阻塞发版的风险项。
