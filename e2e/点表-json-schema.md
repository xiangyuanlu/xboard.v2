# XBoard v2 点表 JSON 描述格式

> **定位**：本文档定义 E2E 点表的**人可维护源格式**——一个结构化 JSON，由 `e2e/tools/pointtable2xlsx` 渲染成 xboard 能直接消费的 `board_type.xlsx`。
>
> 本文档配套：
> - [`点表-xlsx-最小规格.md`](点表-xlsx-最小规格.md)：解释 xboard 期望的 xlsx 结构
> - [`point-tables/schema/point-table.schema.json`](point-tables/schema/point-table.schema.json)：机读 JSON Schema
> - [`tools/pointtable2xlsx/`](tools/pointtable2xlsx/)：Go 生成器
>
> **Schema 版本**：`"1"`（任何破坏性变更必须递增）

---

## 0. 目录

- [1. 设计目标](#1-设计目标)
- [2. 顶层结构概览](#2-顶层结构概览)
- [3. 顶层字段详解](#3-顶层字段详解)
- [4. 公共测点字段](#4-公共测点字段)
- [5. 协议特化字段](#5-协议特化字段)
- [6. 命令表结构](#6-命令表结构)
- [7. `repeat` 规模化展开](#7-repeat-规模化展开)
- [8. `.sim.json` 伴生产物](#8-simjson-伴生产物)
- [9. 完整示例骨架](#9-完整示例骨架)
- [10. 兼容性承诺](#10-兼容性承诺)

---

## 1. 设计目标

1. **可扩展至 xboard 全协议**：虽然首版只实现 Modbus/SNMP/LECS/Universe/Santak 五类，但 Schema 预留 `protocol` 为开放枚举 + `protocolExtensions.<protocol>` 字段族，后续 iec104 / iec61850 / http / virtual 等协议可无缝扩展。
2. **避免 Git 二进制**：JSON 易 diff、易 review、易复用；xlsx 是生成产物、不入库（加入 `.gitignore`）。
3. **面向"写测试用例"**：逻辑 `caseID` 与物理 `boardType` 解耦，同一份 xlsx 可被多个用例引用或生成变体。
4. **对 xboard 解析零容忍**：所有取值最终变成字符串 cell；布尔按 `0/1`；状态映射、位域、OID 都以结构化对象表达，渲染器负责拼装成 xboard 期望的裸字符串。
5. **一次描述、双产物**：同一份 JSON 同时产出 `xxx.xlsx`（给 xboard）和 `xxx.sim.json`（给模拟器），避免"点表"和"模拟器数据"各维护一套。

---

## 2. 顶层结构概览

```json
{
  "schemaVersion": "1",
  "meta": {
    "caseID": "MVP-A-01",
    "description": "Modbus TCP basic 点表",
    "owner": "qa@xbrother",
    "tags": ["modbus", "basic"]
  },
  "board": {
    "boardType": "2.3.1.1.1.16.6",
    "protocol": "Modbus",
    "language": "zh-CN"
  },
  "setting": {
    "baseInfo": {
      "protocol": "ModbusTcp",
      "retry_times": "3",
      "command_max_register": "127"
    }
  },
  "sheets": {
    "read": [ /* 读测点数组 */ ],
    "write": [ /* 写测点数组 */ ],
    "readSoe": [],
    "command": [ /* 命令表数组 */ ],
    "commandSoe": []
  },
  "repeat": null,
  "simulator": {
    "defaults": { "jitter": 0 },
    "overrides": []
  }
}
```

---

## 3. 顶层字段详解

### 3.1 `schemaVersion`

- 类型：字符串
- 必填：是
- 取值：当前只接受 `"1"`
- 语义：Schema 大版本号。生成器加载时必须校验；未来破坏性变更（字段重命名、强制必填变更）会递增，非破坏性扩展不递增。

### 3.2 `meta`

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `caseID` | string | 是 | 逻辑用例 ID，**与物理 xlsx 文件名解耦**，写进 `manifest.json` 和 `.sim.json`，供 CI 回链 |
| `description` | string | 否 | 给 reviewer 看的一句话 |
| `owner` | string | 否 | 维护负责人（邮箱 / ID） |
| `tags` | string[] | 否 | 分类、过滤用 |
| `baseInfoKnownKeys` | string[] | 否 | **软提示白名单**——生成器会对 `setting.baseInfo` 中不在此列的 key 打 INFO 级别提示（不阻断）；为空则不检查 |

### 3.3 `board`

| 字段 | 类型 | 必填 | 说明 |
| --- | --- | --- | --- |
| `boardType` | string | 是 | 逻辑 `board_type`（如 `"2.3.1.1.1.16.6"`）。生成器执行 `.`→`_` 后派生 xlsx 文件名 |
| `protocol` | string | 是 | 开放枚举：`Modbus` / `ModbusTcp` / `ModbusRtu` / `Snmp` / `Lecs` / `Universe` / `Santak` / `Iec104` / `Iec61850` / `Http` / `Virtual` / ...；首版渲染器识别前 5 个协议族，其它协议若只靠 `设备信息表` + 公共测点列即可，可用"通用渲染器"兜底 |
| `language` | string | 否 | 默认 `"zh-CN"`；规格 v1 只支持中文 sheet 名 |

> **注意**：`board.protocol` 用于**挑选渲染器**；真正写入 xlsx `设备信息表` 的 `protocol` 值来自 `setting.baseInfo.protocol`，两者可以不同（例如前者 `"Modbus"`、后者 `"ModbusTcp"`）。

### 3.4 `setting.baseInfo`

- 类型：`object<string, string>`
- 必填：建议至少包含 `protocol`
- 语义：原样写入 xlsx `设备信息表` 的 B/C 列。**透传**，不做白名单过滤（见第 10 节）。
- 列顺序：按字母序稳定渲染，便于 diff；生成器不按 `meta.baseInfoKnownKeys` 排序，只拿它做"出现但未声明"的软提示。

### 3.5 `sheets`

| 字段 | 类型 | 是否必填 | 对应 xlsx sheet |
| --- | --- | --- | --- |
| `read` | object[] | 大多数协议必填 | `测点表_读` |
| `write` | object[] | 有写点时必填 | `测点表_写` |
| `readSoe` | object[] | 否（v1 预留不渲染） | `测点表_读-SOE` |
| `command` | object[] | Universe/Santak 必填 | `命令表` |
| `commandSoe` | object[] | 否（v1 预留） | `命令表-SOE` |

### 3.6 `repeat`

参见第 7 节。为 `null` 时不做展开。

### 3.7 `simulator`

参见第 8 节。为 `null` 时不产出 `.sim.json`。

---

## 4. 公共测点字段

所有协议的 `sheets.read[]` / `sheets.write[]` 元素都遵循下列**公共字段基座**，随后按 `board.protocol` 追加协议特化字段。

```json
{
  "id": 1,
  "standardID": "VOLT_A",
  "standardName": "A 相电压",
  "dataType": "float",
  "spotType": "采集点",
  "isShow": true,
  "unit": "V",
  "priority": 0,
  "parseFunc": "Dummy",
  "transform": 1.0,
  "transformFunc": "",
  "bitPlace": null,
  "stateMap": null,
  "modbus": { "funcCode": "0x03", "register": "40001" }
}
```

### 4.1 公共字段表

| 字段 | 类型 | 必填 | 渲染到 xlsx 列 | 备注 |
| --- | --- | --- | --- | --- |
| `id` | integer (≥1) | 是 | `序号` | 生成器校验"无重复 + 连续"；`id < 1` 在 xboard `validateSpotInfo` 会被丢弃 |
| `standardID` | string | 建议 | `标准化ID` | |
| `standardName` | string | 建议 | `标准测点名称` | |
| `dataType` | string (`int` / `float` / `string`) | 是 | `数据类型` | 决定 spot/value type；非三者之一按 `string` 处理 |
| `spotType` | string (`采集点` / `设置点` / `计算点` / ...) | 建议 | `测点类型` | `设置点` 会把 `spot_type` 改为 `SConfig` |
| `isShow` | boolean | 是 | `是否展示` | **渲染器强制转换**为 `"1"` / `"0"`；`false` 会被 xboard 丢弃 |
| `unit` | string | 否 | `单位` | |
| `priority` | integer | 否 | `优先级` | 默认 0 |
| `parseFunc` | string | 否 | `解析函数` | SNMP 驱动会硬编码为 `Dummy`，源值被忽略 |
| `transform` | number | 否 | `变比(乘法)` | 渲染为字符串；非法回退 1 |
| `transformFunc` | string | 否 | `转换函数` | Lua / 预注册函数名 |
| `bitPlace` | object \| null | 否 | `bit位` | 结构：`{"offset": int, "length": int?}`；渲染为 `"{offset}-{offset+length-1}"`，`length` 缺省 1 |
| `stateMap` | array \| null | 写点常用 | `状态映射` | `[{"value":"0","label":"Off"},{"value":"1","label":"On"}]` → `"0=Off;1=On"` |

### 4.2 校验规则（共享层）

1. `id` 在同一 sheet 内不能重复，也不能跳号（首版允许跳号，但 warn）。
2. `dataType` 非 `int/float/string` 时告警但不阻断。
3. `isShow = false` 时 warn："此点写入后会被 xboard 静默丢弃；如为反例点表请在 `meta.tags` 加 `negative`"。
4. `bitPlace.offset >= 0` 且 `length >= 1`。
5. `stateMap` 的 `value` 必须是可 `atoi` 的整数字符串。

---

## 5. 协议特化字段

每条测点可以带一个与 `board.protocol` 对齐的嵌套对象，承载协议特化字段。字段命名统一 **camelCase**，由渲染器负责映射到 xlsx 列。

### 5.1 Modbus (`modbus`)

| 字段 | 类型 | 读 | 写 | 渲染到列 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `funcCode` | string | ✔ | ✔ | `功能码` | 十六进制字符串，如 `"0x03"` |
| `register` | string \| object | ✔ | ✔ | `寄存器号` | 支持 `"40001"` / `"40001-40010"` / `{"start": 40001, "end": 40010}`，后者渲染为 `"40001-40010"` |

### 5.2 SNMP (`snmp`)

| 字段 | 类型 | 读 | 写 | 渲染到列 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `oid` | string | ✔ | ✔ | `OID` | 纯数字 + 点号走常规分支；非 `^[0-9.]+$` 走 regex 分支 |
| `flag` | string (`trap` / `""`) | ✔ | - | `flag` | `trap` 会归入 `cmdTrap` |

### 5.3 LECS (`lecs`)

| 字段 | 类型 | 读 | 写 | 渲染到列 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `cid1` | string | ✔ | ✔ | `CID1` | 十六进制字符串 |
| `cid2` | string | ✔ | ✔ | `CID2` | 十六进制字符串 |
| `cmdInfo` | string | ✔ | ✔ | `CMDINFO` | 原样透传 |
| `byteLength` | string \| object | ✔ | ✔ | `字节长度` | 读支持 `"size"` / `"offset-size"` / `{"offset": n, "size": m}`；写只支持单值 `"size"` 或 `{"size": m}` |

### 5.4 Universe (`universe`)

| 字段 | 类型 | 读 | 写 | 渲染到列 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `commandID` | string | ✔ | ✔ | `命令序号` | **写点必须以 `X` 开头**；必须在 `sheets.command[]` 里存在同名命令 |
| `offset` | string \| integer | ✔ | - | `偏移量` | 整数走固定偏移分支；非数字字符串走字段名分支 |
| `byteLength` | integer | ✔ | ✔ | `字节长度` | 非法时 xboard 回退为 0 |

### 5.5 Santak (`santak`)

| 字段 | 类型 | 读 | 写 | 渲染到列 | 说明 |
| --- | --- | --- | --- | --- | --- |
| `commandID` | string | ✔ | - | `命令序号` | 必须在 `sheets.command[]` 的 `id` 字段里存在 |
| `testPointCode` | integer | ✔ | - | `测点序号` | `atoi` 比较 |

### 5.6 协议未识别时的兜底

- 若 `board.protocol` 不在首版五类内，但测点只依赖公共字段（场景：`virtual` 协议等），渲染器走"**通用测点渲染器**"：只写公共列 + `设备信息表`，不写 `命令表`。
- 此路径专门给"新协议首个原型"用，正式协议接入必须写独立渲染器。

---

## 6. 命令表结构

### 6.1 数据模型

```json
"command": [
  {
    "id": "CMD_READ_VOLT",
    "description": "读 A 相电压",
    "modbus": { "funcCode": "0x03", "startReg": "40001", "endReg": "40010" },
    "universe": null,
    "santak": null
  }
]
```

命令表同样按 `board.protocol` 分发特化字段：

### 6.2 Modbus (`command[].modbus`)

渲染到 `命令表` 前 3 列：

| 字段 | 列下标 | xboard 语义 |
| --- | --- | --- |
| `funcCode` | 0 | 功能码（hex） |
| `startReg` | 1 | 起始寄存器 |
| `endReg` | 2 | 结束寄存器 |

### 6.3 Universe (`command[].universe`)

每条命令可以带多个 `flows`，渲染时**每个 flow 渲染为一行**，`cmdArgs[0]` 用同一个 `id`：

```json
{
  "id": "CMD_UNI_READ_1",
  "universe": {
    "flows": [
      { "flowID": "flowA", "nodeID": "nodeA", "params": "" },
      { "flowID": "flowB", "nodeID": "nodeB", "params": "a=1;b=2" }
    ]
  }
}
```

渲染到 `命令表` 下标：

| 列下标 | 来源 | 说明 |
| --- | --- | --- |
| 0 | `command[].id` | 命令 ID；写命令以 `X` 开头 |
| 1 | `flows[i].flowID` | `UniverseFlow.flowId` |
| 2 | `flows[i].nodeID` | `UniverseFlow.nodeId` |
| 3 | `flows[i].params` | 参数串；空则写空字符串 |

### 6.4 Santak (`command[].santak`)

Santak `命令表` 位置敏感且第 4 列被用两次。Schema 直接表达"命令模板"而非下标：

```json
{
  "id": "CMD_SNT_STATUS",
  "santak": {
    "label": "读 UPS 状态",
    "template": "Q1\r",
    "responseHead": "(",
    "responseTail": "\r"
  }
}
```

渲染到 `命令表` 的下标映射（**第 4 列被写入两次**）：

| 列下标 | 来源 | 代码映射 |
| --- | --- | --- |
| 0 | `id` | `cmdArgs[0]` → `cmdId` |
| 1 | `label`（可选，xboard 不读，仅为可读性） | `cmdArgs[1]` |
| 2 | `responseHead` | `cmdArgs[2]` → `rspHead` |
| 3 | `template` | `cmdArgs[3]` → `cmdTpl` 与 `body` 同时使用 |
| 4 | `responseTail` | `cmdArgs[4]` → `rspTail` |

生成器校验：`id`、`template`、`responseHead`、`responseTail` 必填；少一项整行会被 xboard 丢弃。

### 6.5 LECS / SNMP

当前代码不消费 `命令表`。生成器默认不写；若 JSON 中存在 `sheets.command` 且 `board.protocol ∈ {Lecs, Snmp}`，生成器 WARN："此协议不消费命令表，本 sheet 将被写入但不影响 xboard 行为"。

---

## 7. `repeat` 规模化展开

### 7.1 动机

E2E 压力用例常需要万点级点表（`MVP F-02`）。手写 10000 个测点不现实；`repeat` 让一条模板生成 N 条测点。

### 7.2 结构

```json
"repeat": {
  "read": [
    {
      "count": 1000,
      "vars": {
        "i": { "from": 1, "step": 1 }
      },
      "template": {
        "id": "${i}",
        "standardID": "VOLT_${i}",
        "standardName": "Point_${i}",
        "dataType": "float",
        "isShow": true,
        "modbus": {
          "funcCode": "0x03",
          "register": "${40000 + i}"
        }
      }
    }
  ],
  "write": [],
  "command": []
}
```

### 7.3 插值规则（v1）

- 支持两类占位符：
  - `${var}`：变量直接替换（整数 or 字符串）
  - `${expr}`：简单算术（`+` / `-` / `*`），仅支持整数 + 变量；不做完整表达式引擎
- `vars` 每个变量必须提供 `from` + `step`；类型为整数。
- 插值发生在渲染前，展开后进入共享校验（重复 `id` 等）。
- **嵌套最多 1 层**：`repeat` 数组里每条元素自己不能再套 `repeat`。
- **展开预览**：`pointtable2xlsx generate -preview 5` 会在控制台 dump 前 5 条展开结果。

### 7.4 与 `sheets.read` 的合并顺序

渲染时按 `sheets.read` → `repeat.read` 依次 append；展开的测点 `id` 必须不与 `sheets.read` 冲突。生成器在 `expand` 阶段做全局去重检查。

---

## 8. `.sim.json` 伴生产物

### 8.1 目标

每份点表搭配一份 `sim.json`，告诉模拟器"被问到 OID X 或寄存器 Y 时返回什么值"。源数据和期望值同一处维护，避免点表 / 模拟器脚本漂移。

### 8.2 数据源

JSON 中的 `simulator.defaults` + `simulator.overrides` + 每个测点（读/写）里可附的 `sim` 字段：

```json
"simulator": {
  "defaults": { "jitter": 0 },
  "overrides": [
    { "address": "40001", "value": 220.5, "jitter": 0.1 }
  ]
}
```

```json
{
  "id": 2,
  "standardName": "Point_2",
  "modbus": { "funcCode": "0x03", "register": "40002" },
  "sim": { "value": 10.0, "jitter": 0 }
}
```

### 8.3 生成产物结构

```json
{
  "schemaVersion": "1",
  "caseID": "MVP-A-01",
  "boardType": "2.3.1.1.1.16.6",
  "protocol": "Modbus",
  "points": [
    {
      "id": 1,
      "standardID": "VOLT_A",
      "address": "0x03/40001",
      "value": 220.5,
      "jitter": 0.1
    },
    {
      "id": 2,
      "standardID": "VOLT_B",
      "address": "0x03/40002",
      "value": 10.0,
      "jitter": 0
    }
  ]
}
```

- `address` 由协议决定：
  - Modbus：`{funcCode}/{register}`
  - SNMP：`{oid}`
  - LECS：`{cid1}/{cid2}/{cmdInfo}`
  - Universe：`{commandID}@{offset}`
  - Santak：`{commandID}/{testPointCode}`
- `value` 默认从 `spot.sim.value` 取；缺省时从 `simulator.overrides[].address` 匹配；再缺省则取 `simulator.defaults.value`；还缺省则字段整体不写、由模拟器按默认策略回答。

> **v1 产物不做语义校验**：生成器只产出 JSON、不验证"每个测点都有模拟值"；模拟器消费侧需要时再加校验。

---

## 9. 完整示例骨架

见 `point-tables/examples/*.basic.json`（任务 `go-examples` 落地）。此处给出 Modbus 最短示例：

```json
{
  "schemaVersion": "1",
  "meta": {
    "caseID": "MVP-A-01",
    "description": "Modbus TCP 两点基础读",
    "tags": ["modbus", "basic"]
  },
  "board": {
    "boardType": "modbus.basic.demo",
    "protocol": "Modbus",
    "language": "zh-CN"
  },
  "setting": {
    "baseInfo": {
      "protocol": "ModbusTcp",
      "retry_times": "3"
    }
  },
  "sheets": {
    "read": [
      {
        "id": 1,
        "standardID": "VOLT_A",
        "standardName": "A相电压",
        "dataType": "float",
        "spotType": "采集点",
        "isShow": true,
        "unit": "V",
        "modbus": { "funcCode": "0x03", "register": "40001" },
        "sim": { "value": 220.5 }
      },
      {
        "id": 2,
        "standardID": "CURR_A",
        "standardName": "A相电流",
        "dataType": "float",
        "spotType": "采集点",
        "isShow": true,
        "unit": "A",
        "modbus": { "funcCode": "0x03", "register": "40002" },
        "sim": { "value": 10.0 }
      }
    ],
    "write": [],
    "command": []
  }
}
```

生成产物：
- `generated/modbus_basic_demo.xlsx`（`.` → `_`）
- `generated/MVP-A-01.sim.json`
- `generated/manifest.json`（累加记录）

---

## 10. 兼容性承诺

| 类别 | 向后兼容策略 |
| --- | --- |
| 新增协议 | 在 `board.protocol` 开放枚举 + 新测点字段 `protocolExtensions.<protocol>` 追加，不递增 `schemaVersion` |
| 新增公共测点字段（可选） | 追加字段、默认可空；不递增版本 |
| 字段重命名 / 强制必填变更 | **必须**递增 `schemaVersion` 为 `"2"`，旧生成器明确拒绝加载 |
| `repeat` 插值语法增强 | 在 v1 内追加能力（如支持 `%` 算术），旧文件仍然能渲染 |
| `.sim.json` 产物结构变更 | 独立字段 `sim_schema_version`（未来追加），与主 `schemaVersion` 解耦 |

**禁止**在不递增 `schemaVersion` 的情况下：
- 变更已有字段的类型（如把 `isShow` 从 bool 改 int）
- 变更字段语义（如 `register` 从"起始"改为"范围"）
- 移除字段

---

## 附录 A：JSON Schema 文件

机读版本保存在 [`point-tables/schema/point-table.schema.json`](point-tables/schema/point-table.schema.json)。任何编辑器都可加载做自动补全 / 校验。
