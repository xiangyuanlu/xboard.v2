# XBoard v2 E2E 点表源仓（JSON）

本目录是 E2E 测试使用的"可读、可 diff、可 code review"的点表**源文件**：JSON 格式，按协议示例分目录管理。每个 JSON 文件经 [`tools/pointtable2xlsx`](../tools/pointtable2xlsx) 生成器渲染后产出 xboard 真正消费的 `*.xlsx` 以及配套的 `.sim.json`（模拟器使用）。

> **不要在仓库里维护 `.xlsx` 二进制**。xlsx 是生成物，应在 CI 或本地构建阶段即时生成并以 artifact 形式消费。

---

## 0. 目录结构

```
e2e/
├─ 点表-xlsx-最小规格.md     # 规格（xboard 期望的 xlsx 结构 / 静默陷阱 / 协议列集）
├─ 点表-json-schema.md       # Schema 人类文档（设计目标 / 字段语义 / repeat / 模拟器）
└─ point-tables/
   ├─ README.md              # 本文件
   ├─ schema/
   │  └─ point-table.schema.json   # 机器可读 Schema（IDE/CI 校验用）
   └─ examples/
      ├─ 01-modbus-write-and-cmd.json
      ├─ 02-snmp-trap-and-write.json
      ├─ 03-lecs-bytelen-boundary.json
      ├─ 04-universe-x-cmd-repeat.json
      └─ 05-santak-5col-boundary.json
```

和 Go 生成器的关系：

```
点表-xlsx-最小规格.md  ──(规格契约)──┐
                                      ├─→ 1-to-1 ┬─→ tools/pointtable2xlsx/render/*.go
点表-json-schema.md   ──(Schema)─────┘           └─→ tools/pointtable2xlsx/model/*.go

point-tables/examples/*.json ──generate──→ generated/*.xlsx + *.sim.json + manifest.json
                             ──validate──→ CI gate（非零退出）
tools/pointtable2xlsx/  ──inspect──→ 反向对账真实仓库样本
```

---

## 1. 落位指引（把 xlsx 送到 xboard）

xboard 启动时 `LoadManager::LoadFromExcel` 按下面顺序寻找点表文件（`pkg/template/load_template.cpp:32-49`）：

1. `/xbrother/app/xtemplate/drivers/`
2. `$RT_ROOT_PATH/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/`
3. `/home/xbrother/projects/au02/X86_DEBUG/xtemplate/drivers/`

文件名派生规则：`board_type` 中的 `.` 全部替换为 `_`，再拼 `.xlsx`。例如：

```
boardType = "2.3.1.1.1.16.6"  →  /xbrother/app/xtemplate/drivers/2_3_1_1_1_16_6.xlsx
boardType = "e2e.modbus.happy" →  /xbrother/app/xtemplate/drivers/e2e_modbus_happy.xlsx
```

E2E 环境下通常用容器 bind-mount 将生成目录挂进路径 1。生成器**不负责**运行时路径注入，只产出 `manifest.json` 把相对路径落地记录下来。

关键约束：

- **同轮测试中 `boardType` 禁止复用**。xboard 的 `TemplateManager` 是 10 槽 LRU，缓存命中即用旧模板，不会二次加载；要测"换点表"必须**换 boardType**（在 JSON 的 `board.boardType` 里改）。
- `.xlsx` 文件名严禁做其它归一化（小驼峰、kebab-case、去中文等都禁止）。生成器已经做了且仅做 `.` → `_` 替换。

---

## 2. 三个命令看懂整条链

以仓库根目录为 CWD：

```powershell
# 构建生成器
cd e2e\tools\pointtable2xlsx
go build -o ptx.exe .\cmd\pointtable2xlsx

# (1) 校验：Schema + xboard 语义级检查。validate 失败非零退出，是 CI 阻断点。
.\ptx.exe validate -in ..\..\point-tables\examples\01-modbus-write-and-cmd.json

# (2) 生成：xlsx + .sim.json + manifest.json
.\ptx.exe generate -in ..\..\point-tables\examples\01-modbus-write-and-cmd.json `
  -out ..\..\point-tables\generated

# (3) 反向对账：把 xboard 真实样本或生成产物 dump 成 JSON，与规格第 3~9 节比对
.\ptx.exe inspect -in ..\..\..\configs\xtemplate\drivers\zh-CN\2_3_1_1_1_16_6.xlsx -format json
```

另外还有两个辅助命令：

```powershell
# 打印协议的最小列/sheet 规格摘要
.\ptx.exe print-spec -protocol modbus
.\ptx.exe print-spec -protocol universe

# 预览 repeat 展开结果（前 N 行）
.\ptx.exe generate -in ...\04-universe-x-cmd-repeat.json -out generated -preview 3
```

---

## 3. 5 个示例覆盖的边界

每个示例都选中一个**必须回归**的 xboard 语义边界（来自规格文档 §4 的静默忽略陷阱）：

| 示例 | 覆盖协议 | 关键边界 | 代码位置 |
| --- | --- | --- | --- |
| `01-modbus-write-and-cmd.json` | Modbus TCP | 读/写测点共存 + 状态映射（`0=关;1=开`）+ bit位切片 + 手动 `命令表` 多分组 | `modbus_command_builder.cpp:27-44, 210-228` |
| `02-snmp-trap-and-write.json` | SNMPv2c | `flag=trap` 归入 `cmdTrap`；write 点 `dataType=string/int` 决定 PDU | `snmp_command_builder.cpp:155-173, 242-253` |
| `03-lecs-bytelen-boundary.json` | LECS | 读点 `字节长度` 两段 `offset-size` vs 写点单值 `SimpleHexAtoi`；`command_version` hex | `lecs_command_builder.cpp:82-86, 127-138, 225-228` |
| `04-universe-x-cmd-repeat.json` | Universe | 命令 ID `"X"` 开头 → `controlCmds_`（不进 `read_commands_`）；同命令多 flow 合并；`repeat` 批量展开 16 点 | `universe_command_builder.cpp:28-50`、`universe_command.cpp:21-23` |
| `05-santak-5col-boundary.json` | Santak | `命令表` 列数 `< 5` 整行跳过；第 4 列（下标 3）被 xboard 复用 2 次（`cmdTpl` + `body`） | `santak_command_builder.cpp:78-82` |

---

## 4. 静默陷阱速查（和规格 §4 一一对应）

**新建 JSON 时请先对照这份清单。**

| 现象 | 原因 | 规避方式 |
| --- | --- | --- |
| 点表加载后数据库里"少了一行" | `测点表_读/写` 首列（`序号`）某行为空 → xboard `break` 停止读取，**后面整表丢失** | 生成器已保证 `序号` 必填；JSON 里使用 `repeat` 或显式填 id，不要留空槽 |
| 某个点"建了但采不到" | `是否展示 = 0` → `spot.isDisplay=false`，`validateSpotInfo` 静默丢弃 | JSON `"isShow": true`，生成器把布尔转 `"1"` / `"0"` |
| `设备信息表` 里多出一条无用 kv（如 `name=value`） | 真实样本习惯在 `设备信息表` 第一行写 `分组 / name / value / 描述` 表头；**xboard 不跳过**，会 ingest 成 `baseInfo_["name"]="value"` | 本生成器一律从第 1 行起写 kv，不复制该历史惯例；若外部模板带表头，只要 key 不是驱动消费的 key，副作用为零 |
| `功能码` 写 `3` 而不是 `0x03` | xboard 用 `SimpleHexAtoi`；`"3"` 合法（十进制也能 hex 解析），但规范写 hex 便于人工对账 | JSON 一律写 `"0x03"`，生成器不做纠正 |
| Universe 写命令没触发 | 命令 ID 没以 `X` 开头 → 归入读命令，`Writable()=false`  | JSON `commandID: "XCMD_..."`；生成器 validate 会提示"写点引用的命令 ID 应以 X 开头" |
| Santak 命令行 "没了" | 命令表第 4 列（下标 3）是空串 → 本行列数 `< 5` 被整行跳过 | 生成器按 `{id, label, responseHead, template, responseTail}` 五元组强制写满，label 允许是人眼可读名（xboard 本身不读） |
| OID `"1.3.6.1.2.1.1.5.0"` 被归成 `cmdRegex` | OID 含非 `^[0-9.]+$` 字符（如 `IF-MIB::ifInOctets`） | 规范写成纯点号数字；若确有正则 OID 场景，在 `meta.tags` 里显式标注 |
| 同 `boardType` 改点表"不生效" | `TemplateManager` LRU 命中返回旧模板 | 同轮测试中换 `boardType`；或 E2E 测试前清空 `/tmp/xbrother_tmpl_cache`（取决于实现，见 `drivers/foundation/src/template_manager.cpp`） |
| xlsx cell 打开显示"科学计数法" | 单元格以数值类型写入，OpenXLSX 回读成 `1.4e+04` | 生成器已强制所有 cell 为 text（`@`），不要手工改 xlsx 样式 |
| `procotol_filename` 看起来像拼错 | 历史遗留拼写（`protocol` vs `procotol`），真实模板长期如此 | **不要**修正，下游工具链会匹配错误拼写 |

---

## 5. CI 片段

### 5.1 GitHub Actions

```yaml
name: e2e-point-tables

on:
  pull_request:
    paths:
      - 'e2e/point-tables/**'
      - 'e2e/tools/pointtable2xlsx/**'
      - 'pkg/template/**'
      - 'drivers/*/modbus_*command_builder.cpp'
      - 'drivers/snmp/snmp_command_builder.cpp'
      - 'drivers/lecs/lecs_command_builder.cpp'
      - 'drivers/universe/**'
      - 'drivers/santak/**'

jobs:
  build-and-test:
    runs-on: ubuntu-latest
    defaults:
      run:
        working-directory: e2e/tools/pointtable2xlsx
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-go@v5
        with: { go-version: '1.22' }

      - name: go test (generator self-tests + round-trip)
        run: go test ./...

      - name: build CLI
        run: go build -o ptx ./cmd/pointtable2xlsx

      - name: validate every example JSON
        run: |
          set -e
          for f in ../../point-tables/examples/*.json; do
            echo "::group::validate $(basename "$f")"
            ./ptx validate -in "$f"
            echo "::endgroup::"
          done

      - name: generate every example (golden dry-run)
        run: |
          mkdir -p ../../point-tables/generated
          for f in ../../point-tables/examples/*.json; do
            ./ptx generate -in "$f" -out ../../point-tables/generated
          done
          cat ../../point-tables/generated/manifest.json

      - uses: actions/upload-artifact@v4
        with:
          name: e2e-pointtables
          path: e2e/point-tables/generated/
```

### 5.2 本地 PowerShell 一把梭

```powershell
Set-Location e2e\tools\pointtable2xlsx
go test .\... ; if (-not $?) { throw "tests failed" }
go build -o ptx.exe .\cmd\pointtable2xlsx ; if (-not $?) { throw "build failed" }

Remove-Item -Recurse -Force ..\..\point-tables\generated -ErrorAction SilentlyContinue
Get-ChildItem ..\..\point-tables\examples\*.json | ForEach-Object {
  & .\ptx.exe validate -in $_.FullName
  if ($LASTEXITCODE -ne 0) { throw "validate failed: $($_.Name)" }
  & .\ptx.exe generate -in $_.FullName -out ..\..\point-tables\generated
  if ($LASTEXITCODE -ne 0) { throw "generate failed: $($_.Name)" }
}
Get-Content ..\..\point-tables\generated\manifest.json
```

### 5.3 与 xboard E2E 容器联动

```bash
# 1. 在 CI 产出后，把生成目录当作 driver template 目录挂进 xboard 容器
docker run --rm \
  -v "$PWD/e2e/point-tables/generated:/xbrother/app/xtemplate/drivers/zh-CN:ro" \
  -e RT_ROOT_PATH=/ \
  xboard.v2:e2e ./xboard --conf /etc/xboard/e2e.yaml

# 2. xboard 读点表时只会走第 1 个搜索路径命中；若希望测"配置漂移"场景，
#    挂到第 3 个 debug 路径亦可
```

---

## 6. 新增示例 / 新增协议的标准动作

1. **先更新规格**：在 [`点表-xlsx-最小规格.md`](../点表-xlsx-最小规格.md) 对应协议章节加列或加边界说明。规格是唯一契约源。
2. **再改 Schema**：在 [`schema/point-table.schema.json`](schema/point-table.schema.json) 里加字段；必要时在 [`点表-json-schema.md`](../点表-json-schema.md) 更新人类文档。
3. **跟进生成器**：改 `tools/pointtable2xlsx/internal/render/<proto>.go` 和 `internal/validate/validate.go`。新增协议时复制 `generic` 模板起步。
4. **补 round-trip 单测**：在 `internal/render/roundtrip_test.go` 加一个 `protoCase{}`，保证 inspect 回读结果 ⊇ 规格列集。
5. **落到示例**：在 `point-tables/examples/` 新增一个 `NN-<protocol>-<feature>.json`，**至少覆盖一个静默陷阱**；在本 README 的"5 个示例覆盖的边界"表追加一行。
6. **跑 CI**：`go test ./...` + `validate` + `generate` 三件套必须全绿。

> 规格 / Schema / 生成器 / 示例 / README 的版本保持同步。任何一侧的修订 PR 应在描述里列出"已同步更新的 4 个文件"清单，缺一票否决。
