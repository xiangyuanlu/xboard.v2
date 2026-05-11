# TCP MVP“可信全绿”改造设计

**日期**：2026-04-22  
**作者**：e2e team  
**状态**：draft，待评审

## 1. 背景与问题陈述

当前 `tcp-mvp` 已经在 env-dev 上跑出：

- `21 suites / 35 testcases / 0 failures / 0 errors`
- 11 个 Modbus TCP MVP case 全部返回成功

这说明“现有脚本和现有环境下没有观察到明显失败”，但还不能等价于“真正可信全绿”。当前可信度缺口主要来自 4 类问题：

1. **报告口径偏乐观**  
   `asserter verify` 在“零 finding”时会产出 `0 tests` 的 JUnit，聚合后的 `junit-aggregate.xml` 实际主要在统计 `status_verdict.py` 和 `self_heal_timing.py`，没有把主 `verify` 的通过显式展示出来。

2. **主断言没有形成完整闭环**  
   当前 `e2e/.run/local/tcp-mvp/lib.sh` 的 `run_verify` 只传了 `intent.jsonl` 和 `xboard.jsonl`，没有把 `sim.jsonl` 和 `.sim.json` 真正接回 `asserter verify`。结果是：
   - `L2` 主要退化为“用 intent 当 oracle”
   - 稳态窗计算退化到默认 `scanInterval=5000ms`
   - 采集成功、故障注入是否真的作用到 simulator，缺少主判据里的独立证据

3. **辅助断言粒度偏粗**  
   `status_verdict.py` 和 `self_heal_timing.py` 现在按“窗口内所有选中样本的并集”判定，不是按每个 `rid`、每个 `channel` 分别判定。这会允许：
   - 某个桶静默，但另一个桶有样本时仍判通过
   - 单个点位恢复滞后，被“最快恢复的桶”掩盖
   - `NATS` 稀疏出样本时，仍可能看起来是绿的

4. **case 之间的环境隔离不够硬**  
   当前脚本主要依赖 happy path 清理。`stage` 目录复用、fault 注入回滚不统一、失败后继续跑下一 case 时的自恢复不足，都可能让复跑结果带有偶然性。

本设计的目标，是把 `tcp-mvp` 从“看起来全绿”升级为“报告真实、断言闭环、粒度够细、复跑稳定”的**可信全绿**。

## 2. 设计目标

本轮改造完成后，`tcp-mvp` 的“全绿”必须同时满足以下 4 个条件：

1. **报告真实**  
   聚合报告必须显式包含主 `asserter verify` 的通过结果，不能再出现“主断言通过但 JUnit 中是 0 tests”的情况。

2. **主断言闭环**  
   每个 case 的 `verify` 必须同时使用：
   - `intent.jsonl`
   - `sim.jsonl`
   - `xboard.jsonl`
   - `.sim.json` / 等效 scan 配置

3. **辅助断言细粒度**  
   `status` 与时延类断言必须按 `rid × channel` 粒度判定，不能再按样本并集取巧。

4. **环境可重复**  
   任一 case 失败后，下一 case 也必须在已知干净状态下开始；同一套环境连续重跑两次，结果应可解释、可复现。

### 成功标准

- 人看 `junit-aggregate.xml` 就能知道主 `verify` 是否执行且通过
- 任意一个 `rid` 或任意一个 required channel 静默，辅助断言都会 fail
- `sim.jsonl` 丢失、为空、未参与验证时，case 直接 fail，不允许退回“只靠 intent 自证”
- J01/J04 不再只做“观察”，而是有明确的 stress 窗口门禁
- 同一环境连续跑两轮，第二轮不会吃到第一轮遗留的 `iptables` / `tc` / sim fault / stage 污染

## 3. 非目标

本轮**不**做以下事情：

- 不把 `tcp-mvp` shell case 全量迁移到 Go testcase
- 不扩展 Modbus RTU 覆盖
- 不把 `/value` 纳入本轮 MVP gating；本轮仍以 `http-collect` 和 `nats` 为 required channel
- 不在本轮实现完整的 L6 统计平台；只补齐当前 J/R case 需要的硬门禁能力

## 4. 备选方案与取舍

### 方案 A：只修报告口径

只修 `report.go`、`merge_junit.py` 和 `run-all.sh`，让“35 tests”不再误导。

**优点**：改动小、见效快。  
**缺点**：只能保证“说真话”，不能保证“真的更严”。

### 方案 B：可信闭环型（推荐）

在修正报告口径的基础上，同时补齐：

- `sim.jsonl` / `.sim.json` 回流 `verify`
- `status` / timing 按 `rid × channel` 严格判定
- case 环境隔离与失败后自恢复
- J 类 stress 窗口硬门禁

**优点**：覆盖“报告真实 + 主判据可信 + 辅助判据不取巧 + 复跑稳定”四个核心问题。  
**缺点**：改动跨 `asserter`、shell runner、Python tools 三层。

### 方案 C：全面重构型

在方案 B 基础上，顺手把 `tcp-mvp` 迁到 Go harness，并统一为 Go testcase。

**优点**：长期收益最大。  
**缺点**：范围过大，会把“先把可信度补齐”与“重构执行框架”耦合在一起，不适合作为当前第一轮。

**结论**：采用**方案 B：可信闭环型**。

## 5. 推荐方案

### 5.1 总体架构

```mermaid
flowchart LR
    Script[case script]
    Intent[intent.jsonl]
    XbLive[e2e-asserter live xboard.jsonl]
    SimA[e2e-simctl-tcp sim.jsonl]
    SimB[e2e-simctl-tcp-2 sim.jsonl]
    Slice[per-case slicing and staging]
    Verify[asserter verify]
    Status[status_verdict.py]
    Timing[self_heal_timing.py]
    Merge[merge_junit.py + rollup]

    Script --> Intent
    XbLive --> Slice
    SimA --> Slice
    SimB --> Slice
    Intent --> Verify
    Slice --> Verify
    Slice --> Status
    Slice --> Timing
    Verify --> Merge
    Status --> Merge
    Timing --> Merge
```

一个 case 只有在以下 4 个 gate 都通过时，才允许被解释为“绿”：

- `G1`：主 `verify` 在聚合报告中**显式可见**
- `G2`：主 `verify` 使用了 `intent + sim + xboard + sim-doc`
- `G3`：辅助断言按 `rid × channel` 严格通过
- `G4`：本 case 在干净环境下启动，并在结束时完成自清理

### 5.2 报告模型：先保证“不会骗人”

#### 5.2.1 `asserter` 的 JUnit 必须永远有测试项

当前 `report.go` 只在存在 finding 时才生成 `<testcase>`，导致“零 finding = 0 tests”。改造后：

- `junit.xml` 始终包含一个 **summary suite**
- summary suite 至少包含：
  - `overall` testcase：本 case 的主判决
  - 每个已执行 layer 一个 testcase，例如 `L1 summary`、`L2 summary`、`L4 summary`、`L5 summary`
- 如果存在 blocking finding：
  - 对应 layer summary testcase 失败
  - failure body 内嵌该 layer 的 finding 摘要
- 如果存在 warn finding：
  - testcase 仍可通过
  - 细节写入 `system-out` 与 `summary.json`

现有按 finding 展开的 detail suite 可以保留，用于调试；但**summary suite 是聚合报告和 CI 的主入口**。

#### 5.2.2 聚合报告要区分“主断言”和“辅助断言”

`merge_junit.py` 与 `run-all.sh` 需要输出两层结论：

- `junit-aggregate.xml`：供 CI ingest
- `rollup.json`：供 README / 聊天汇报使用，至少包含：
  - `verify_cases_passed`
  - `status_cases_passed`
  - `timing_cases_passed`
  - `total_failures`
  - `failing_cases`

这样后续结案报告不再用“总 tests 数”替代“覆盖真实性”。

### 5.3 主断言闭环：`verify` 必须真的看到 simulator

#### 5.3.1 每个 case 生成自己的 `sim.jsonl`

`lib.sh::case_end` 在导出 `xboard.jsonl` 的同时，也要：

- 从 `e2e-simctl-tcp` 导出 `tcp.sim.jsonl`
- 从 `e2e-simctl-tcp-2` 导出 `tcp-b.sim.jsonl`
- 按 `case-start` 时间切片
- 合并为当前 case 的 `sim.jsonl`

本轮仍采用脚本先行，因此 `sim.jsonl` 的切片逻辑与 `xboard.jsonl` 一样，继续放在 `lib.sh` 中完成。

#### 5.3.2 `run_verify` 显式传入闭环所需元数据

`run_verify` 必须改为显式传入：

- `--sim-trace`
- `--sim-doc`
- `--north-push-interval-ms`

当前 TCP MVP 两块板的 `limit_interval` 都是 `1000ms`，且点表扫描节奏一致，因此本轮可以接受“共享 scan 配置”的实现；后续若出现不同 `scanInterval` 的 board，再扩展为多 doc keyed by board。

#### 5.3.3 缺失闭环输入时直接 fail

对 `tcp-mvp` runner 而言，下列情况必须视为阻塞失败：

- `sim.jsonl` 文件不存在
- `sim.jsonl` 文件为空
- `.sim.json` / 等效 scan 配置不存在

也就是说，本轮不允许再发生“sim trace 没接上，但 verify 退回 intent fallback 仍然绿”的情况。

### 5.4 辅助断言加严：从“样本并集”改为“桶级严格判定”

#### 5.4.1 `status_verdict.py` 默认进入 strict matrix 模式

改造后，`status_verdict.py` 的核心判定单位变成：

- `bucket = (rid, channel)`

每个 window 都必须在**每个 bucket 上单独通过**，最终 case 只有在所有 bucket 都通过时才通过。

新规则：

- 任一 bucket 没有样本：fail
- 任一 bucket 有不符合 window 条件的样本：fail
- 任一 bucket 出样本过稀疏：fail

为解决“只有一条 NATS 样本也算过”的问题，工具需要额外支持**样本密度约束**。推荐实现为：

- runner 传入 `channel interval` 配置，例如：
  - `http-collect=1000ms`
  - `nats=2000ms`
- tool 检查窗口内任意相邻样本 gap 是否超过 `3 × interval`
- 超过则记为 `gap failure`

这样既能兜住“完全静默”，也能兜住“偶尔冒一条样本”的伪绿。

#### 5.4.2 `self_heal_timing.py` 改为按 bucket 量化，并取最坏值门禁

改造后，`fault_detect_s` 与 `recovery_s` 不再只看“第一条符合条件的样本”，而是：

- 对每个 `(rid, channel)` 单独计算
- 输出 `per_bucket` 结果
- 取**最坏 bucket** 作为 case 的 gating 指标

任何 bucket：

- 没有观察到 `status != 1`
- 没有观察到恢复后的 `status == 1`
- 时延超过 SLA

都应导致该 case fail。

#### 5.4.3 J01 / J04 的 stress 窗口必须变成硬门禁

当前 J01 / J04 只对 baseline / recovery 做硬断言，stress 期间只“观察不判”。这不符合“可信全绿”的要求。

本轮要把 stress 窗口补成显式门禁，推荐策略是：

- 对 stress window 引入**比例门禁**，例如：`status == 1` 比例必须达到阈值
- 同时保留**最大 gap 门禁**，防止“样本太少但比例很好看”

本轮只需要支持 TCP MVP 用到的有限表达，不需要设计通用统计 DSL。目标是让 J01 / J04 不再是“靠解释过关”。

### 5.5 runner 硬化：失败后也必须能恢复

#### 5.5.1 stage 必须唯一，不能复用旧目录

`run_verify` 当前复用 `/work/cases/$CASE_ID`。改造后要引入 `RUN_ID` / `CASE_RUN_ID`：

- 本地工作目录唯一
- 容器内 stage 目录唯一
- 复制前先明确清理目标 stage

这样可以消除“docker cp 失败但旧文件还在，verify 继续吃上轮数据”的风险。

#### 5.5.2 fault 注入必须走统一 cleanup stack

`lib.sh` 需要提供统一的 cleanup stack：

- 每次 `fault-on` 时注册对应 revert 动作
- `EXIT` / `INT` / `TERM` / case fail 都执行 cleanup

cleanup 至少要覆盖：

- `iptables DROP`
- `tc qdisc`
- simctl fault profile
- `pause/unpause`
- `stop/start`

原则是：**失败可以保留 artefact，但不能把环境带脏给下一个 case。**

#### 5.5.3 `run-all.sh` 在 case 之间做 preflight / recover

`run-all.sh` 在每个 case 前后都要有明确的健康检查：

- `e2e-xboard` 进程存活
- 两个 simctl 控制面可访问
- `e2e-asserter` trace 可写
- `e2e-netjuggler` 没有残留 `iptables` / `tc`

如果上一 case 失败，则先执行 recover，再决定是否继续跑后续 case。

## 6. 文件职责与改动边界

本轮主要改动这些文件：

| 路径 | 职责 |
|---|---|
| `e2e/asserter/internal/report/report.go` | 让 JUnit 永远有 summary suite，并承载 layer 级主判决 |
| `e2e/asserter/internal/report/report_test.go` | 补零 finding、blocking finding、warn finding 三类 JUnit 用例 |
| `e2e/asserter/cmd/asserter/verify.go` | 把已执行 layers 等元数据传给 report 层 |
| `e2e/.run/local/tcp-mvp/lib.sh` | 增加 sim trace 导出/切片/合并、stage 唯一化、cleanup stack、preflight |
| `e2e/.run/local/tcp-mvp/run-all.sh` | 增加 run id、recover、rollup 输出、分类汇总 |
| `e2e/.run/local/tcp-mvp/tools/status_verdict.py` | strict matrix、gap 检测、stress window 硬门禁 |
| `e2e/.run/local/tcp-mvp/tools/self_heal_timing.py` | per-bucket timing、worst-bucket gating |
| `e2e/.run/local/tcp-mvp/tools/merge_junit.py` | 保留 summary suite，并生成 rollup |
| `e2e/.run/artifacts/tcp-mvp/README.md` | 结案口径从“总 tests”改成“主断言 + 辅助断言”分开展示 |

本轮不要求修改 `docker-compose.yaml` 拓扑；现有 simctl trace 输出和 volume 布置已足够支撑闭环。

## 7. 实施顺序

### 阶段 1：报告真实

目标：让主 `verify` 在 JUnit 中显式可见，不再出现 `0 tests` 误导。

交付物：

- `report.go` 的 summary suite
- `report_test.go` 的零 finding / 有 finding 测试
- `merge_junit.py` / `run-all.sh` 的分类汇总

### 阶段 2：闭环接线 + runner 自清洁

目标：让每个 case 的 `verify` 真正吃到 `sim + intent + xboard + scan config`，并保证失败后环境可恢复。

交付物：

- `lib.sh` 导出并切片 `sim.jsonl`
- `run_verify` 传 `--sim-trace --sim-doc --north-push-interval-ms`
- 唯一 stage、cleanup stack、preflight / recover

### 阶段 3：辅助断言严格化

目标：把 `status` / timing 从“样本并集判定”改成“bucket 级严格判定”。

交付物：

- `status_verdict.py` strict matrix
- `status_verdict.py` gap 门禁
- `self_heal_timing.py` per-bucket worst-case

### 阶段 4：J 类 stress 窗口门禁化

目标：J01 / J04 不再依赖“人工解释”，而是有明确、稳定的 stress 窗口判据。

交付物：

- J01 / J04 的 stress window 规则
- case 脚本切换到新规则
- 文档更新

### 阶段 5：全量复跑与结案口径修正

目标：用新口径重跑一轮，确认“可信全绿”成立，并更新 README / 报告文字。

交付物：

- 新的 `junit-aggregate.xml`
- 新的 `rollup.json`
- 更新后的 `README.md`

## 8. 验收标准

### 8.1 报告层

- `mvp-a-01/mvp-a-01/junit.xml` 不再是 `tests="0"`
- 顶层聚合能明确区分：
  - 主 `verify`
  - `status_verdict`
  - `self_heal_timing`

### 8.2 闭环层

- `mvp-a-01` 的 `summary.json` / `timeline.html` 中 `sim` lane 非空
- 人为截断或删除 `sim.jsonl` 时，case 必须失败
- 不再允许默认 `scanInterval=5000ms` 悄悄生效

### 8.3 粒度层

- 人为让某一个 `rid` 的 `nats` 静默时，`status_verdict.py` 必须只点名该 bucket 失败
- R01 若某个 bucket 恢复慢于其它 bucket，最终以最坏 bucket 判失败

### 8.4 环境层

- 任意 fault case 中途失败后，下一 case 启动前 runner 能清掉残留故障
- 同一环境连续跑两次，第二轮不会因为残留 `iptables` / `tc` / sim fault / stage 数据而出现伪绿

### 8.5 J 类门禁层

- J01 / J04 的 stress window 必须有明确 pass/fail 结果
- 结案报告中不再出现“stress 期不硬断言，只观察”这种口径

## 9. 风险与缓解

- **风险：不同 channel 的出样周期不同，gap 阈值不好统一**  
  缓解：runner 显式传入 `channel interval` 配置，不在工具内写死。

- **风险：双板未来可能出现不同 scanInterval**  
  缓解：本轮先按 TCP MVP 当前同配置实现；若后续出现差异，再扩展为 per-board sim doc。

- **风险：JUnit 数量变化影响现有 README 口径**  
  缓解：同步引入 `rollup.json`，后续汇报统一以分类计数为准。

- **风险：J 类 stress 门禁若阈值拍得过紧，会放大环境噪声**  
  缓解：先以实测数据设保守阈值，并把阈值来源写回文档。

## 10. 下一步

spec 评审通过后，按第 7 节的顺序实施：

1. 报告真实
2. 闭环接线 + runner 自清洁
3. 辅助断言严格化
4. J 类 stress 窗口门禁化
5. 全量复跑与结案口径修正
