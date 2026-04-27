# XBoard v2 点表 XLSX 最小生成规格

> **定位**：本文档规定 E2E 使用的 `board_type.xlsx` 点表**必须满足的最小结构**——sheet 命名、列集合、键值规则、位置敏感点、静默忽略陷阱。
>
> 本文档是 [`点表-json-schema.md`](点表-json-schema.md) 和 `e2e/tools/pointtable2xlsx/` 生成器的**唯一契约源**。生成器输出的 xlsx 必须符合本规格，xboard `LoadManager::LoadFromExcel` 才会正确消费。
>
> **规格版本**：v1 · 对齐代码快照 2026-04 · 语言：`zh-CN`（sheet 名称和列名均为中文）

---

## 0. 目录

- [1. 代码参考来源](#1-代码参考来源)
- [2. 通用约定](#2-通用约定)
- [3. 通用 sheet 结构](#3-通用-sheet-结构)
  - [3.1 `设备信息表`（键值表，无表头）](#31-设备信息表键值表无表头)
  - [3.2 `测点表_读` / `测点表_写`（有表头）](#32-测点表_读--测点表_写有表头)
  - [3.3 `命令表`（有表头 / 位置敏感）](#33-命令表有表头--位置敏感)
  - [3.4 `测点表_读-SOE` / `命令表-SOE`（可选）](#34-测点表_读-soe--命令表-soe可选)
  - [3.5 `分组表`（占位，不渲染）](#35-分组表占位不渲染)
  - [3.6 `部署注意事项`（纯人工信息，不消费）](#36-部署注意事项纯人工信息不消费)
- [4. xboard 静默忽略陷阱（先看这一节）](#4-xboard-静默忽略陷阱先看这一节)
- [5. Modbus 协议规格](#5-modbus-协议规格)
- [6. SNMP 协议规格](#6-snmp-协议规格)
- [7. LECS 协议规格](#7-lecs-协议规格)
- [8. Universe 协议规格](#8-universe-协议规格)
- [9. Santak 协议规格](#9-santak-协议规格)
- [10. 文件命名与落位](#10-文件命名与落位)
- [11. 规格扩展方针](#11-规格扩展方针)

---

## 1. 代码参考来源

| 行为 | 代码位置 |
| --- | --- |
| 文件名派生、sheet 分发、表头解析 | [`pkg/template/load_template.cpp`](../pkg/template/load_template.cpp) |
| Sheet 名 / 列名常量 | [`pkg/template/label.h`](../pkg/template/label.h) |
| 公共测点字段 (`序号 / 标准化ID / 标准测点名称 / 数据类型 / 是否展示 / 测点类型`) | [`drivers/foundation/src/spot_build.cpp`](../drivers/foundation/src/spot_build.cpp) |
| Modbus 协议解析 | [`drivers/modbus/modbus_command_builder.cpp`](../drivers/modbus/modbus_command_builder.cpp) |
| SNMP 协议解析 | [`drivers/snmp/snmp_command_builder.cpp`](../drivers/snmp/snmp_command_builder.cpp) |
| LECS 协议解析 | [`drivers/lecs/lecs_command_builder.cpp`](../drivers/lecs/lecs_command_builder.cpp) |
| Universe 协议解析 | [`drivers/universe/universe_command_builder.cpp`](../drivers/universe/universe_command_builder.cpp) · [`drivers/universe/protocol/universe_command.cpp`](../drivers/universe/protocol/universe_command.cpp) |
| Santak 协议解析 | [`drivers/santak/santak_command_builder.cpp`](../drivers/santak/santak_command_builder.cpp) · [`drivers/santak/protocol/santak_command.h`](../drivers/santak/protocol/santak_command.h) |

---

## 2. 通用约定

1. **字符集 / 区域**：sheet 名和列名统一 `zh-CN` 中文字符串（`设备信息表`、`测点表_读` 等）；内容字段统一 UTF-8。
2. **半角规范**：括号 `()`、分号 `;`、等号 `=` 一律写半角。xboard 虽然会对列名做 `（）` → `()` 的归一化（见 `load_template.cpp:94`），但规格**强制 JSON 源写半角**、生成器**不做二次归一化**。
3. **数值类 cell 一律以字符串写入 xlsx**：寄存器号、OID、功能码、字节长度、偏移量、位域都作为 Excel 文本 cell（Excelize 的 `@` 数字格式）。xboard 内部使用 `absl::SimpleAtoi` / `SimpleHexAtoi` / `SimpleAtod`，对字符串最友好，可同时兼容十进制 / 十六进制书写。避免 OpenXLSX 回读浮点时丢精度。
4. **布尔 → 整数**：`是否展示` 必须写 `"1"` 或 `"0"`；JSON 中允许 `true / false`，由生成器强制转换。`isDisplay=0` 在 `validateSpotInfo`（见 `modbus_command_builder.cpp:423`）会被**静默丢弃**。
5. **行连续性**：`测点表_读 / 写` 和 `命令表` 的首列（通常是 `序号`）**一旦空白，后续整表被截断**——并非"跳过该行"，而是 `break` 停止读取（`load_template.cpp:110, 143, 176, 208, 240`）。
6. **不允许冗余空列**：生成器按**列下标**写入，`label.h` 中的列名仅是"标题字典"，xboard 按表头找下标。SNMP / Modbus / LECS 都是"先查表头 → 拿下标 → 取值"模式；Santak / Universe 的 `命令表` 是**位置硬读**（见下节），必须按"固定列顺序"渲染。
7. **同一 `boardType` 禁止被多用例复用**：`TemplateManager` 是 10 槽 LRU，同轮用例内用同一 `boardType` 只会命中缓存。

---

## 3. 通用 sheet 结构

### 3.1 `设备信息表`（键值表，无表头）

- **sheet 名**：`设备信息表`（`label.h::Label_SHEET_DEVICE_INFO`）
- **读取规则**：逐行读 `valList[1]` 作 key、`valList[2]` 作 value，B 列空就 `continue`（`load_template.cpp:65-79`）
- **列顺序**（强制）：

| 列下标 | Excel 列 | 语义 | 是否必填 |
| --- | --- | --- | --- |
| 0 | A | 占位/分组名（随意，不被读取） | 否 |
| 1 | B | **key** | 是（空则该行被跳过） |
| 2 | C | **value** | 随用法，通常非空 |
| 3+ | D... | 描述/备注（不读取） | 否 |

- **规格强制：生成器不写表头**。理由是：`load_template.cpp:65-79` 对**所有行**执行同一逻辑，不做"跳过第一行"处理。如果第一行写了 `分组 / name / value / 描述`，xboard 会照常写入 `baseInfo_["name"] = "value"`——由于没有任何 driver 读取 key 为 `"name"`，**实际副作用为 0**，但会污染 `baseInfo_` 的 dump 输出，增加排障噪音。**生成器一律从第 1 行开始写第一对 k/v**。
- **反向对账（2026-04 仓库样本 `2_3_1_1_1_16_6.xlsx`）**：真实模板确实使用 `分组 / name / value / 描述` 作为第一行表头；`common / 2.0 / 厂家` 等业务行从第 2 行起。这说明线上模板长期带有"名义表头"，xboard 静默容忍；但这属于"历史惯例"而非规范，**生成器不复制该惯例**。
- **通用 key 集**（不同协议子集如下）：

| key | 场景 | 用法 |
| --- | --- | --- |
| `protocol` | 所有协议 | 当 `BoardInfo.protocol` 为空时兜底填此字段（`modbus_command_builder.cpp:130`、`snmp_command_builder.cpp:66`、其它同） |
| `retry_times` | 所有协议 | 覆盖或参与比较 `transfer_param` 中的 `retry_times`；上限受 `Board::MaxTryNum` 掩码限制 |
| `lua_file` | Modbus 专用 | 写入 `BoardInfo.reserved_fields["lua_file"]`，驱动 Lua 扩展（`modbus_command_builder.cpp:135-137`） |
| `max_oid_count` | SNMP 专用 | 单次请求最大 OID 个数；小于 1 回退 30（`snmp_command_builder.cpp:105-110`） |
| `command_max_register` | Modbus 专用 | 自动命令中单命令最大寄存器数；小于 1 回退 127（`modbus_command_builder.cpp:258-264`） |
| `command_version` | LECS 专用 | 16 进制版本号，无法解析则整表加载失败（`lecs_command_builder.cpp:82-86`） |
| `limit_interval` | **仅** IEC104 / localos 消费 | **对本规格 5 协议（modbus/snmp/lecs/universe/santak）为 no-op**——采集间隔来自 CMDB `BoardInfo.limit_interval`，不从点表读（`iec104_command_builder.cpp:40`、`localos_command_builder.cpp:63`） |

- **透传策略**：生成器对 `baseInfo` 中**不识别**的 key 也要原样写入，不做白名单过滤。协议驱动会按需要去 `baseInfo_` 里查找自有 key。
- **元数据 key（对 5 协议均为"文档型"，不被驱动消费）**：真实模板中常见的 `company / model / type / board_type / auth_code / procotol_filename / procotol_caption / author / create_time / standard_model / template_name / version / group` 均**不被 5 个目标协议的 `*_command_builder.cpp` 读取**，是 UI/资产/人工排障用途。生成器原样透传即可，不做校验也不做白名单。
- **历史拼写**：真实样本使用 `procotol_filename` / `procotol_caption`（"protocol" 拼错为 "procotol"）。生成器**不要自动纠错**：线上工具链已围绕错误拼写形成惯例，纠正反而会破坏下游匹配。Schema 文档需要显式注明"此为历史拼写，请照抄"。

### 3.2 `测点表_读` / `测点表_写`（有表头）

- **sheet 名**：`测点表_读` / `测点表_写`（`label.h::Label_SHEET_READ_SPOT` / `Label_SHEET_WRITE_SPOT`）
- **读取规则**：`row 1` 是表头（`valTxt` 空的列会被跳过但**列下标不变**），`row 2+` 是数据行，直到首列空白为止（`load_template.cpp:82-146`）
- **公共列**（由 `SpotBuilderHelper::BuildSpot` 消费）：

| 列名 | 语义 | 读/写表都要 | 必填 | 备注 |
| --- | --- | --- | --- | --- |
| `序号` | 测点 id，`atoi` 解码；`id < 1` 在 `validateSpotInfo` 会被丢弃 | 是 | 是 | 不写会导致整表截断 |
| `标准化ID` | 上报 `standard_id`，字符串 | 是 | 建议 | 写报表关联用 |
| `标准测点名称` | `Spot::name` | 是 | 建议 | 空不致命但影响看板 |
| `数据类型` | `int` / `float` / 其它（string） | 是 | 是 | 决定 `spot_type`、`value_type`；影响 SNMP 写点的值类型（`snmp_command_builder.cpp:242-253`） |
| `测点类型` | `设置点` 则 `spot_type = SConfig`；其它为采集测点 | 是 | 建议 | |
| `是否展示` | `atoi`，0 即静默丢弃该测点 | 是 | 是 | 写 `"1"` / `"0"` |

- **其它通用可选列**（被各协议按需读取）：`解析函数`、`变比(乘法)`、`转换函数`、`bit位`、`优先级`、`单位`、`状态映射`（主要是写点）。列名来源见 `label.h`。
- **`状态映射` 格式**：`"0=Off;1=On"`，分隔符 `;` 和 `=` 都半角。所有有写点的协议都走同一套解析（Modbus/SNMP/LECS/Universe；`snmp_command_builder.cpp:220-230` 等）。
- **`bit位` 格式**：`"offset-end"`，例如 `"0-3"`。渲染时从结构化输入拼出，`offset` 必写；`end` 可省略表示 1-bit。
- **`优先级` 放置规则**（反向对账发现）：`优先级` 列**仅** `GetReadSpotPropertyValue` 取用（modbus/snmp/lecs/universe/santak `*_command_builder.cpp` 均如此），**写点的 `优先级` 列是 no-op**。真实样本 `2_3_1_1_1_16_6.xlsx` 的 `测点表_写` 反而带了 `优先级`、`测点表_读` 反而没带——这是历史遗留写法，规格建议生成器**只在 `测点表_读` 渲染 `优先级`**。
- **文档/UI 型可选列**（在 `label.h` 定义但**所有 5 个目标协议的 command_builder 都不读取**，属于人工/前端展示用途，生成器透传但不做校验）：

| 列名 | `label.h` 常量 | 实际消费者 | 规格态度 |
| --- | --- | --- | --- |
| `协议测点名称` | `Label_ProtocolSPointName` | 无（仅前端） | 可选；与 `标准测点名称` 并列存在时常用作"设备原生名" |
| `字段1` / `字段2` / `字段3` / `字段4` | `Label_Field1..4` | `iio` / `http` driver 使用（非本规格 5 协议） | 目标 5 协议下为纯装饰列，生成器可按 Schema 透传 |
| `设置建议` | `Label_SetSuggest` | 无 | 前端设置向导提示 |
| `设置提示` | `Lable_SetRemidder` | 无 | 前端设置向导提示 |
| `数值边界` | `Label_Boundary` | 无 | 前端边界说明 |
| `寄存器别名` | `Label_REG_Name` | 无 | 前端 / 文档用途 |

- **列顺序**：规格**不强制**通用列的物理顺序，但**强烈建议**按"`序号`、`标准化ID`、`标准测点名称`、`数据类型`、`测点类型`、`是否展示`、`解析函数`、`变比(乘法)`、`转换函数`、`bit位`、`优先级`、`单位`、`状态映射` + 协议特化列"的稳定顺序写入，便于人工对账。

### 3.3 `命令表`（有表头 / 位置敏感）

- **sheet 名**：`命令表`（`label.h::Label_SHEET_COMMAND`）
- **按协议有三种消费模式**：

| 协议 | 必须 | 表头敏感度 | 下标硬读 |
| --- | --- | --- | --- |
| Modbus | 否（用作"手动分组" + 自动补齐） | 只用 `cmdArgs[0..2]`，不查表头 | 是（前 3 列分别是：`功能码(hex)` / `起始寄存器` / `结束寄存器`，`modbus_command_builder.cpp:27-44`） |
| Universe | 是 | 只用 `cmdArgs[0..3]` | **是**（列位置决定语义，见第 8 节） |
| Santak | 是 | 不查表头 | **是**（前 5 列位置决定语义，见第 9 节，**第 4 列被用两次**） |
| SNMP | 不使用 | - | - |
| LECS | 不使用 | - | - |

- 对位置敏感的协议，生成器按"固定列顺序"渲染，表头可以写但不被代码消费；**严禁在中间列留空**（空列会打乱下标）。

### 3.4 `测点表_读-SOE` / `命令表-SOE`（可选）

- **sheet 名**：`测点表_读-SOE` / `命令表-SOE`（`label.h::Label_SHEET_SOE_READ_SPOT` / `Label_SHEET_SOE_COMMAND`）
- 目前仅 Modbus 的 SOE 流程会消费（`modbus_command_builder.cpp:54-80, 362-413`），列定义与主 SHEET 一致。
- **第一版生成器不落地**，但 Schema 要预留字段（`sheets.readSoe` / `commands.soe`），避免后续需要时做破坏性重构。

### 3.5 `分组表`（占位，不渲染）

`label.h::Label_SHEET_GROUP` 存在且 `load_template.cpp:246` 有 `sheetExists` 判断，但当前实现是**空分支**。规格明确：生成器不写该 sheet；如果源 xlsx 有此 sheet，`inspect` 子命令只做 dump、不做校验。

### 3.6 `部署注意事项`（纯人工信息，不消费）

- **sheet 名**：`部署注意事项`（`label.h` 内**未定义常量**，xboard 代码**不读取**该 sheet）
- 真实样本 `2_3_1_1_1_16_6.xlsx` 带有该 sheet，用于记录"添加路径 / 设备铭牌照片 / 登录账号/密码 / 调试注意事项 / 备注"等**现场部署信息**，是交付团队的人工材料。
- 规格态度：
  - 生成器**第一版不生成**该 sheet（避免把"部署现场资料"与"E2E 自动化点表"耦合）。
  - `inspect` 子命令**只 dump、不校验**；此 sheet 缺失**不作为 E2E 失败原因**。
  - 如将来需要配套生成，在 JSON Schema 里以 `deploymentNotes: []` 的独立字段承载，不和 `sheets` 混排。

---

## 4. xboard 静默忽略陷阱（先看这一节）

下列情况 xboard 不会报错、不会 log ERROR，但你的测点会**悄悄消失**。规格 / Schema / 生成器 / 文档都必须显式规避。

### 4.1 通用（所有协议）

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `测点表_读/写` 或 `命令表` 首列空白 | 整表从该行起**截断**（不是跳行） | `load_template.cpp:110, 143, 176` |
| `设备信息表` 第一行写表头 | **xboard 不会跳过，表头被当成一对 key/value 入库**（B 列 = key、C 列 = value）。真实样本的 `name/value` 表头被照常 ingest 成 `baseInfo_["name"] = "value"`，但因无 driver 消费该 key，副作用表面为零——仍属于规格禁止写法。 | `load_template.cpp:65-79` |
| `设备信息表` B 列空白 | 该行被 `continue` 跳过 | `load_template.cpp:73` |
| `设备信息表` 同一 key 多行 | 后写者覆盖先写者（`baseInfo_[kTxt] = ...`），无告警 | `load_template.cpp:78` |
| `是否展示 = 0` | `spot.isDisplay = false`，`validateSpotInfo` 返回 false，不会建立命令 | `spot_build.cpp:64-69` + `*_command_builder.cpp::validateSpotInfo` |
| `序号` 无法 `atoi`（含空、非数字） | `spot.id = 0`，后续 `validateSpotInfo` 判 `id < 1` 丢弃 | `spot_build.cpp:27-33` |
| 全角括号 / 前后空格 | 列名会被归一化为半角、去空格 | `load_template.cpp:94, 127, 160, 193, 225` |
| xlsx 单元格写数字而非字符串 | OpenXLSX 回读可能变科学计数法，`SimpleAtoi` 失败 | 未显式处理，**必须由生成器规避** |
| `TemplateManager` LRU 命中（同 `boardType` 重复加载） | 用**旧**模板继续跑，不重新加载 | `drivers/foundation/src/template_manager.cpp` |
| `优先级` 写到 `测点表_写` | 5 个目标协议均从 `读` 表取 `优先级`，`写` 表该列 no-op | `modbus_command_builder.cpp:177`、`snmp_command_builder.cpp:128`、`lecs_command_builder.cpp:98`、`universe_command_builder.cpp:125`、`santak_command_builder.cpp:96` |
| 真实样本 `procotol_*`（protocol 拼错为 procotol） | 历史拼写，下游自成生态，**生成器不要自动纠错** | 仓库样本 `2_3_1_1_1_16_6.xlsx::设备信息表` |

### 4.2 Modbus 专属

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `功能码` 非法十六进制 | 本行 `continue`（读点不建命令、也不进 `code_group`） | `modbus_command_builder.cpp:210-214` |
| `功能码 <= 0` | `continue` | `modbus_command_builder.cpp:215` |
| `寄存器号` 无法 `StrSplit` 出值 | `continue` | `modbus_command_builder.cpp:217-223` |
| `寄存器号` 起始非法 | `continue`；结束非法但起始合法则回退 `end = start` | `modbus_command_builder.cpp:223-228` |
| 手动 `命令表` 列数 < 3 | 该命令行 `continue` | `modbus_command_builder.cpp:28` |
| 手动 `命令表` 第 0/1 列空 | 该命令行 `continue` | `modbus_command_builder.cpp:29` |
| 手动 `命令表` 的 `功能码` 非法 hex | 该命令行 `continue` | `modbus_command_builder.cpp:33` |
| `设备信息表` 无 `protocol` 且 `BoardInfo.protocol` 空 | `buildBoardBaseInfo` 返回 false（整体构建失败） | `modbus_command_builder.cpp:129-134` |

### 4.3 SNMP 专属

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `OID` 为空 | 本读点 `continue` | `snmp_command_builder.cpp:155-158` |
| `OID` 非 `^[0-9.]+$`（含字母 / 斜杠） | 归入 `cmdRegex` 分支，而非常规 `cmdSnmp` | `snmp_command_builder.cpp:170-173` |
| `flag = "trap"` | 归入 `cmdTrap` 分支 | `snmp_command_builder.cpp:166-169` |
| `version` 或 `community` 在 `transfer_param` 中缺失 | `BuildSpotsCommands` 直接返回 -1（整 board 构建失败） | `snmp_command_builder.cpp:101-103` |
| `数据类型` 非 `int/float/string` | 写点 `val_t_snmp` 默认 `SVInt` | `snmp_command_builder.cpp:242-253` |

### 4.4 LECS 专属

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `CID1` 或 `CID2` 非法 hex 或 `<= 0` | 本行 `continue` | `lecs_command_builder.cpp:127-138` |
| 写点 `字节长度` 非法或 `<= 0` | `continue` | `lecs_command_builder.cpp:225-228` |
| `protocol_param.addr` 无法 `SimpleAtoi` | `BuildSpotsCommands` 返回 -1 | `lecs_command_builder.cpp:77-79` |
| `设备信息表.command_version` 无法 `SimpleHexAtoi` | 整体构建失败（-1） | `lecs_command_builder.cpp:82-86` |

### 4.5 Universe 专属

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `命令表` 列数 < 3 | 整行 `continue` | `universe_command_builder.cpp:28` |
| `命令表` 第 0 列或第 1 列空 | 整行 `continue` | `universe_command_builder.cpp:29` |
| 命令 ID 不以 `"X"` 开头 | 归入**读命令**；Writable() 为 false | `universe_command.cpp:21-23, 37-39` |
| 命令 ID 以 `"X"` 开头 | 归入 **controlCmds_**（写命令），**不进 `read_commands_`** | `universe_command_builder.cpp:46-50` |
| 测点 `字节长度` 非法 | `size = 0`，parser 建立但数据解不出 | `universe_command_builder.cpp:162-166` |
| 测点 `偏移量` 非纯数字 | 走"非数字偏移分支"，`spotCmdMap_` 保存原始字符串 | `universe_command.cpp:69-90` |

### 4.6 Santak 专属

| 触发条件 | 行为 | 代码位置 |
| --- | --- | --- |
| `命令表` 列数 < 5 | 整行 `continue` | `santak_command_builder.cpp:78` |
| 读点 `命令序号` 在命令表里找不到 | 不会匹配到任何 `SantakCommand`，测点未挂入命令 | `santak_command_builder.cpp:128-135` |
| 读点 `测点序号` 无法 `atoi` | `spotIdInCmdInt = 0`，后续 `TryPushSpot` 按 0 比较 | `santak_command_builder.cpp:125-127` |

---

## 5. Modbus 协议规格

### 5.1 必需 sheet

| sheet | 必需 | 备注 |
| --- | --- | --- |
| `设备信息表` | 是 | 至少包含 `protocol`（如果 `BoardInfo.protocol` 未从 CMDB 注入） |
| `测点表_读` | 是 | 至少 1 行有效测点 |
| `测点表_写` | 否 | 无写点可留空 sheet 或直接不写 |
| `命令表` | 否 | 只在需要"手动分组"时写；未写则全部走自动分组 |
| `测点表_读-SOE` / `命令表-SOE` | 否 | SOE 独立链路，第一版生成器不写 |

### 5.2 `设备信息表` 最小 key 集

| key | 建议 | 说明 |
| --- | --- | --- |
| `protocol` | `ModbusTcp` 或 `ModbusRtu` | 仅当 `BoardInfo.protocol` 未注入时必填 |
| `retry_times` | `3` | 可选；会和 `transfer_param.retry_times` 取较大者 |
| `command_max_register` | `127` | 自动命令的最大寄存器数 |
| `lua_file` | 视业务 | 可选；透传到 `reserved_fields["lua_file"]` |

### 5.3 `测点表_读` / `测点表_写` 专属列

| 列名 | 读 | 写 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `功能码` | ✔ | ✔ | 十六进制字符串 | 是 | `SimpleHexAtoi`；非法 `continue`；`<=0` 也 `continue`（仅读表） |
| `寄存器号` | ✔ | ✔ | 十进制字符串或 `start-end` | 是 | 可写单值 `"40001"` 或范围 `"40001-40010"`；读表用范围 |
| `变比(乘法)` | ✔ | ✔ | 数值字符串 | 否 | 非法回退 1 |
| `解析函数` | ✔ | ✔ | 字符串 | 否 | 传 `BinarySpotParser`；建议 `Dummy` 或业务函数名 |
| `转换函数` | ✔ | ✔ | 字符串 | 否 | Lua 表达式 / 注册函数名 |
| `bit位` | ✔ | ✔ | `offset` 或 `offset-end` | 否 | 位域提取 |
| `优先级` | ✔ | - | 整数字符串 | 否 | 默认 0 |
| `单位` | ✔ | - | 字符串 | 否 | |
| `状态映射` | - | ✔ | `"0=Off;1=On"` | 否 | 写点状态字典 |

### 5.4 `命令表`（可选，手动分组）

按列下标硬读，前 3 列固定语义：

| 下标 | 语义 | 类型 | 必填 |
| --- | --- | --- | --- |
| 0 | 功能码（hex） | 字符串 | 是 |
| 1 | 起始寄存器 | 整数字符串 | 是 |
| 2 | 结束寄存器 | 整数字符串 | 是 |

超过 3 列的数据会被 xboard 忽略，但生成器不应多写无意义列（保持稳定）。

---

## 6. SNMP 协议规格

### 6.1 必需 sheet

| sheet | 必需 | 备注 |
| --- | --- | --- |
| `设备信息表` | 是 | |
| `测点表_读` | 是 | |
| `测点表_写` | 否 | |
| `命令表` | 否 | SNMP 构建不消费 |

### 6.2 `设备信息表` 最小 key 集

| key | 建议 | 说明 |
| --- | --- | --- |
| `protocol` | `SnmpV2c` 或 `SnmpV3` | 兜底填充用 |
| `max_oid_count` | `30` | 单次请求最大 OID 个数 |
| `retry_times` | `3` | 可选 |

> `BoardInfo.transfer_param` 必须含 `version=` 与 `community=`，否则整 board 构建失败（不是 xlsx 的责任，但生成器示例须提示）。

### 6.3 `测点表_读` / `测点表_写` 专属列

| 列名 | 读 | 写 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `OID` | ✔ | ✔ | 点号数字字符串，可有前后 `.` | 是 | 非 `^[0-9.]+$` 归入 `cmdRegex` |
| `flag` | ✔ | - | 字符串，`trap` 或空 | 否 | `"trap"` 归入 `cmdTrap` |
| `数据类型` | - | ✔ | `int/float/string` | 是（写点） | 决定 SNMP 写入的 PDU 类型 |
| `变比(乘法)` | ✔ | ✔ | 数值字符串 | 否 | |
| `转换函数` | ✔ | ✔ | 字符串 | 否 | |
| `bit位` | ✔ | - | `offset-end` | 否 | |
| `优先级` | ✔ | - | 整数字符串 | 否 | |
| `单位` | ✔ | - | 字符串 | 否 | |
| `状态映射` | - | ✔ | `"0=Off;1=On"` | 否 | |

- SNMP 读点的 `解析函数` 被硬编码为 `"Dummy"`（`snmp_command_builder.cpp:126`），源数据写了也被忽略。
- `OID` 前后的 `.` 会被 `StripPrefix/Suffix`，生成器不必显式规避，但为可读性建议写成无前后 `.` 的形式。

---

## 7. LECS 协议规格

### 7.1 必需 sheet

| sheet | 必需 | 备注 |
| --- | --- | --- |
| `设备信息表` | 是 | 至少含 `command_version` |
| `测点表_读` | 是 | |
| `测点表_写` | 否 | |
| `命令表` | 否 | LECS 构建不消费 |

### 7.2 `设备信息表` 最小 key 集

| key | 建议 | 说明 |
| --- | --- | --- |
| `protocol` | `Lecs` | 兜底填充 |
| `command_version` | `0x21` | 16 进制；**无法解析时 BuildSpotsCommands 返回 -1** |
| `retry_times` | `3` | 可选 |

> `BoardInfo.transfer_param` 必须含 `addr=`，否则 `BuildSpotsCommands` 返回 -1。

### 7.3 `测点表_读` / `测点表_写` 专属列

| 列名 | 读 | 写 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `CID1` | ✔ | ✔ | 十六进制字符串 | 是 | `SimpleHexAtoi` + `<=0` 丢弃 |
| `CID2` | ✔ | ✔ | 十六进制字符串 | 是 | 同上 |
| `CMDINFO` | ✔ | ✔ | 字符串 | 否 | 透传到 `TryPushSpot` |
| `字节长度` | ✔ | ✔ | `size` 或 `offset-size` | 写必填 | 写点 `SimpleHexAtoi`，读点 `SimpleAtoi`；写点 `<=0` 丢弃 |
| 公共列（`变比(乘法)` 等） | ✔ | ✔ | 同第 3.2 节 | 可选 | |

- 读点 `字节长度` 支持两段 `offset-size`，只写一段则 `offset = -1`。
- 写点 `字节长度` 只取单值（`SimpleHexAtoi`）。

---

## 8. Universe 协议规格

### 8.1 必需 sheet

| sheet | 必需 | 备注 |
| --- | --- | --- |
| `设备信息表` | 是 | |
| `测点表_读` | 是 | |
| `测点表_写` | 否 | 有写点必须配合 `命令表` 中的 `X*` 写命令 |
| `命令表` | **是** | Universe 的核心，**位置敏感硬读** |

### 8.2 `设备信息表` 最小 key 集

| key | 建议 | 说明 |
| --- | --- | --- |
| `protocol` | `Universe` | |
| `retry_times` | `3` | 可选 |

### 8.3 `测点表_读` / `测点表_写` 专属列

| 列名 | 读 | 写 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `命令序号` | ✔ | ✔ | 字符串 | 是 | 必须在 `命令表` 里存在；写点**必须以 `X` 开头** |
| `偏移量` | ✔ | - | 整数字符串 **或** `字段名` | 否 | 纯数字走固定偏移；非数字保存到 `spotCmdMap_` 用字段名定位 |
| `字节长度` | ✔ | ✔ | 整数字符串 | 建议 | 解析函数使用；非法时 `size=0` |
| `bit位` | ✔ | ✔ | `offset-end` | 否 | |
| `变比(乘法)` / `解析函数` / `转换函数` / `优先级` / `单位` | ✔ | ✔ | 同第 3.2 节 | 否 | |
| `状态映射` | - | ✔ | `"0=Off;1=On"` | 否 | |

### 8.4 `命令表`（位置敏感，列下标硬读）

xboard 按下标 `args[0..3]` 取值（`universe_command.cpp:48-53`），有表头也被忽略。推荐表头（仅为可读性）：

| 下标 | 推荐表头 | 语义 | 必填 |
| --- | --- | --- | --- |
| 0 | 命令序号 | 命令 ID（读命令随意；写命令以 `X` 开头） | 是 |
| 1 | 流程ID | `UniverseFlow` 的 `flowId` | 是 |
| 2 | 节点ID | `UniverseFlow` 的 `nodeId` | 是 |
| 3 | 流程参数 | 参数串；可空，若空则内部按 `""` 处理 | 否 |

- 列数 `< 3` 整行 `continue`；`< 4` 则第 4 列以 `""` 处理。
- 同一 `命令序号` 的多行会被合并成一个 `UniverseCommand`（累加 `flows_`）。
- **写命令**（`X*`）进入 `controlCmds_`，**不会**进入 `read_commands_`。

---

## 9. Santak 协议规格

### 9.1 必需 sheet

| sheet | 必需 | 备注 |
| --- | --- | --- |
| `设备信息表` | 是 | |
| `测点表_读` | 是 | |
| `测点表_写` | 否 | Santak 当前只支持读 |
| `命令表` | **是** | 位置敏感硬读，**列数 < 5 整行跳过** |

### 9.2 `设备信息表` 最小 key 集

| key | 建议 | 说明 |
| --- | --- | --- |
| `protocol` | `Santak` | |
| `retry_times` | `3` | 可选 |

### 9.3 `测点表_读` 专属列

| 列名 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `命令序号` | 字符串 | 是 | 必须存在于 `命令表` 的第 0 列 |
| `测点序号` | 整数字符串 | 是 | `atoi`，无法解析则按 0 比较 |
| 公共列（`变比` / `解析函数` / `转换函数` / `bit位` / `优先级` / `单位`） | 同第 3.2 节 | 否 | |

### 9.4 `命令表`（位置敏感，列下标硬读，第 4 列复用两次）

xboard 按下标 `cmdArgs[0,3,2,3,4]` 构造 `SantakCommand(mode, cmdId, cmdTpl, rspHead, body, rspTail)`（`santak_command_builder.cpp:80-82`）：

| 下标 | 代码映射 | 语义 | 必填 |
| --- | --- | --- | --- |
| 0 | `cmdId` | 命令 ID，与读点的"命令序号"对齐 | 是 |
| 1 | *未使用* | 建议写"命令名"便于人工对账，xboard 不读 | 否 |
| 2 | `rspHead` | 响应头匹配串 | 是 |
| 3 | `cmdTpl` **与** `body` | Santak **第 4 列被用两次**：既作请求模板又作响应体标志 | 是 |
| 4 | `rspTail` | 响应尾匹配串 | 是 |

- **列数 < 5 的行整行跳过**，没有任何提示。
- 第 3 列语义特殊，生成器要在 Schema 里单独表达"命令模板"这一字段，并在渲染时把它同时写入下标 3（与 xboard 第 4 列的双重解释对齐）。

---

## 10. 文件命名与落位

### 10.1 文件名派生

- xboard 在 `LoadManager::LoadFromExcel` 里执行 `absl::StrReplaceAll(brdTypeTxt, {{".", "_"}})` 后拼 `.xlsx`（`load_template.cpp:31`）。
- 其它字符不做 slug 归一化。
- **JSON 源保留逻辑 `boardType = "2.3.1.1.1.16.6"`；生成器输出文件名 `2_3_1_1_1_16_6.xlsx`**。其它归一化（下划线、驼峰等）严禁。

### 10.2 xboard 默认 template 目录搜索序

`LoadManager::LoadFromExcel` 依次尝试（`load_template.cpp:32-49`）：

1. `/xbrother/app/xtemplate/drivers/`
2. `$RT_ROOT_PATH/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/`
3. `/home/xbrother/projects/au02/X86_DEBUG/xtemplate/drivers/`

> **`template_path` 配置目前在主链路没有可靠下发路径**。E2E 容器应通过 bind-mount 把生成目录挂到上述路径之一；本规格不把"运行时路径注入"作为生成器的职责。

### 10.3 并发测试约束

`TemplateManager` 是 10 槽 LRU，且按 `boardType` 缓存。同轮用例中**禁止复用同一 `boardType`**（否则点表热更不会生效）。生成器输出的 `manifest.json` 必须保证 `boardType` 唯一。

---

## 11. 规格扩展方针

- **新协议**：以新章节（`12. iec104` / `13. iec61850` 等）追加，与 JSON Schema 的 `protocolExtensions.<protocol>` 一一对应。
- **新 sheet**：先在 `label.h` 查是否已存在常量；若存在但本规格未收录，则按"可选 sheet"追加到第 3 节；若新增常量，则代码和规格同步修订。
- **列名微调**：若代码新增列（如 `设置建议`、`设置提示`），在对应协议章节第 3 小节追加"可选列"即可。
- **版本化**：本文档的每次修订都更新顶部"规格版本"；对应 Go 生成器的 `schemaVersion` 字段保持同步递增（当前 `"1"`）。
- **回归挂钩**：任何协议 `*_command_builder.cpp` 的改动都应触发本文档对应章节的 review 门控（建议在 CI 用 `files:` 触发器联动）。

---

## 附录 A：反向对账结果（2026-04，对账样本 `2_3_1_1_1_16_6.xlsx`）

生成器定稿前已使用 `pointtable2xlsx inspect` 对仓库真实样本 [`configs/xtemplate/drivers/zh-CN/2_3_1_1_1_16_6.xlsx`](../configs/xtemplate/drivers/zh-CN/2_3_1_1_1_16_6.xlsx) 做了一次全量 dump，对账结果如下：

### A.1 结构对账

- [x] **`设备信息表` 的 key / value 列位置确实是 B / C**：真实样本 A 列为"分组"（如 `设备信息`、`协议信息`、`维护信息`、`协议特性`、`模板信息`），B 列为 key，C 列为 value，D 列为描述——符合 `load_template.cpp:65-79` 只读 `valList[1]`/`valList[2]` 的代码。
- [x] **`设备信息表` 第一行是 `分组 / name / value / 描述`**：xboard 将 `name -> value` 也 ingest 进 `baseInfo_`，但无 driver 消费——规格已记录为**静默陷阱**（§4.1），生成器**不复制该历史惯例**。
- [x] **`测点表_读` / `测点表_写` 表头集合 ⊇ 本规格列集**，实际出现的列全集：`序号 / 协议测点名称 / 标准测点名称 / 变比(乘法) / 解析函数 / 转换函数 / 状态映射 / 字段1 / 字段2 / 字段3 / 字段4 / 标准化ID / 单位 / 数据类型 / 设置建议 / 设置提示 / 是否展示`。`测点表_写` 还多一列 `优先级`，与代码判读规则矛盾（5 个目标协议只从"读"表取 `优先级`）——规格 §3.2 已收录为"历史遗留、no-op"。
- [x] **`命令表` 存在但为空**：真实样本没有手动命令行，符合本规格中 `命令表` 可选的定义。
- [x] **未出现 `测点表_读-SOE`**：真实样本未使用 SOE，与第一版生成器决策一致。
- [x] **出现了 `部署注意事项` sheet**：`label.h` 未定义常量、xboard 不读取——规格已增补 §3.6，并约定生成器第一版不落地、`inspect` 只 dump 不校验。

### A.2 `设备信息表` key 消费矩阵（相对真实样本）

| key | 真实样本值 | 5 协议 command_builder 中是否被消费 | 备注 |
| --- | --- | --- | --- |
| `company` | `Xbrother` | 否 | 元数据 |
| `model` | `彩虹C02凤凰端子-CN` | 否 | 元数据 |
| `type` | `板载IO` | 否 | 元数据 |
| `board_type` | `2.3.1.1.1.16.6` | 否 | 仅供人工核对与 `BoardInfo.board_type` 对齐 |
| `auth_code` | *（空）* | 否 | 元数据 |
| `procotol_filename` | *（空）* | 否 | 元数据（注意"procotol"历史拼写） |
| `procotol_caption` | *（空）* | 否 | 元数据 |
| `author` | `hdc` | 否 | 元数据 |
| `create_time` | `7/13/2022` | 否 | 元数据 |
| `limit_interval` | `1000` | **仅 iec104 / localos 消费**，本规格 5 协议 no-op | 数值型，放在 baseInfo 里其实是 "CMDB 原本该下发" 的 |
| `standard_model` | *（空）* | 否 | 元数据 |
| `protocol` | `rainbowC02glibc` | **是** | 真实样本协议为 `rainbowC02glibc`（定制协议），不在本规格 5 协议范围；但行为一致 |
| `template_name` | `common` | 否 | 元数据 |
| `version` | `2.0` | 否 | 元数据 |
| `group` | `基础设施/监控采集/...` | 否 | 元数据 |

### A.3 规格回写动作

- §3.1 补充"真实样本表头陷阱"、"元数据 key 白名单"、"历史拼写 procotol_*"
- §3.2 补充"其他 UI 型可选列（协议测点名称/字段1~4/设置建议/设置提示/数值边界/寄存器别名）"
- §3.2 明确"优先级只在读表生效"
- §3.6 新增"部署注意事项 sheet（不消费）"
- §4.1 新增"设备信息表表头污染"、"同 key 覆盖"、"优先级放写表 no-op"、"procotol_* 拼写勿纠错"

### A.4 与 JSON Schema 的同步

- [ ] `point-table.schema.json` 需要在 `baseInfo` additional properties 注释里提示"元数据 key 透传、不校验"
- [ ] Schema 注释补充"优先级只应出现在 `测点表_读`"
- [ ] Schema 新增顶层字段占位：`deploymentNotes?: Array<{ title, body }>`（第二版生成器启用；第一版不消费）

> 附录 A 的版本：2026-04，与本规格 v1 同步。后续如有新样本加入反向对账，在 §11 追加修订说明。
