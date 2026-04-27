# pointtable2xlsx

Go CLI 工具：把"人类可维护的 JSON 点表"渲染成 "xboard `LoadManager::LoadFromExcel` 期望的 `.xlsx`"。

契约来源：

- [`e2e/点表-xlsx-最小规格.md`](../../点表-xlsx-最小规格.md)
- [`e2e/点表-json-schema.md`](../../点表-json-schema.md)
- [`e2e/point-tables/schema/point-table.schema.json`](../../point-tables/schema/point-table.schema.json)

使用指引、示例说明、CI 片段请看 [`e2e/point-tables/README.md`](../../point-tables/README.md)。

## 快速开始

```powershell
go test .\...                               # 单测 + round-trip
go build -o ptx.exe .\cmd\pointtable2xlsx  # 编译 CLI

.\ptx.exe validate -in ..\..\point-tables\examples\01-modbus-write-and-cmd.json
.\ptx.exe generate -in ..\..\point-tables\examples\01-modbus-write-and-cmd.json -out ..\..\point-tables\generated
.\ptx.exe inspect  -in ..\..\..\configs\xtemplate\drivers\zh-CN\2_3_1_1_1_16_6.xlsx -format json
.\ptx.exe print-spec -protocol modbus
```

## 目录结构

```
cmd/pointtable2xlsx/     CLI 入口：generate / validate / inspect / print-spec
internal/model/          JSON Spec + FlexInt + RegisterRange / ByteLength / UniverseOffset 自定义反序列化
internal/expand/         repeat 展开：把模板按变量表展开成具体 Spot/Command
internal/validate/       共享 + 协议级校验；validate 失败时 CLI 以非零退出（CI 阻断点）
internal/render/         每协议一个 .go：把 Spec 翻译成 Sheet 矩阵；render/shared.go 持有公共表头/列名常量
internal/xlsxw/          使用 excelize 写出 xlsx（所有 cell 强制 text，避免科学计数法）
internal/sim/            生成配套 .sim.json
internal/inspect/        xlsx 反向 dump，用于反向对账仓库真实样本
```

## 子命令一览

| 子命令 | 目的 | 退出码 |
| --- | --- | --- |
| `generate -in S.json -out D/` | 生成 `<boardType>.xlsx` + `<caseID>.sim.json` + 增量维护 `manifest.json` | 0 / 1（validate/render/write 任一失败） |
| `validate -in S.json` | 只校验，不落盘；带 `-preview N` 可 dump repeat 前 N 行 | 0 / 1 |
| `inspect -in F.xlsx [-format text\|json]` | 结构化 dump 仓库现有 xlsx，用于反向对账 | 0 / 1 |
| `print-spec -protocol modbus\|snmp\|lecs\|universe\|santak` | 打印该协议最小 sheet 和列集摘要 | 0 |

## 开发守则

- **规格先行**：改代码之前先改 `点表-xlsx-最小规格.md`，再改 `point-table.schema.json`，最后写 / 改 Go 代码和 round-trip 单测。任何一条链路缺项都会在下一次人工对账时暴露。
- **不要给 cell 填数值类型**：`SetCellStr` + 自定义 `@` 数字格式，避免 OpenXLSX 回读成科学计数法。
- **不要在 `内部 expand` 里自动做数值字符串 → JSON 数字的升格**：`FlexInt` 会在 Unmarshal 阶段吸收 `"123"` 和 `123` 两种形态；自动升格会把 `"start-end"` 范围字符串误升成数字。
- **`validate` 对"可修复"场景只发 Warning，对"xboard 静默丢点"场景发 Error**：以"会不会造成线上点数莫名减少"为判据。
