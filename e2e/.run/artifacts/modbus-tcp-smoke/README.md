# E2E MVP Run — Modbus TCP Smoke

本目录存放一次 **跑通型** E2E 执行的现场 + 断言产物。目标：在 `192.168.3.175` 的远端 Docker 上，以
最小可行路径把 `xboard → 采集 → 多出口通道 → asserter` 整条链路跑通，并拿到 L1/L2/L4/L5 断言证据。

## 1. 本次运行基本信息

| 字段 | 值 |
| --- | --- |
| 用例 ID | `modbus-tcp-smoke` |
| 协议 | Modbus TCP（1 个板，2 个点 TEMP/HUMI） |
| 远端 Docker Host | `root@192.168.3.175` |
| Compose 项目 | `e2e-xboard-smoke`（与 host 上其它容器隔离） |
| 静态 IP 子网 | `172.31.77.0/24`（nats `.20` / simctl-tcp `.10` / xboard `.30`） |
| xboard 镜像 | `192.168.3.175:5000/xboard:2.5.4` |
| 模拟器 | `simctl --transport tcp`（读取 `tcp.sim.json`，raw reg 230 / 550） |
| 断言引擎 | `e2e-asserter:local`（本地构建，含 HTTP + NATS collector） |
| 北向推送节奏 | `publish.pushInterval=60s`（由 `collect_ke.json` 决定） |
| asserter 窗口 | 约 4 分 20 秒干净稳态 |
| 观测结果 | `http-collect` 1034 / `http-value` 0 / `nats` 10 |

Modbus RTU 因 `xboard:2.5.4` 基础镜像无 `apk`、无法安装 `socat`（虚拟 PTY）而 **本轮延后**，详见
仓库根目录 `e2e/E2E-MVP落地执行说明书.md` 中 "未决" 章节。

## 2. 归档目录结构

```
modbus-tcp-smoke/
├── README.md                    — 本文件
├── e2e-mvp-report.tar.gz        — 第一次 verify（受历史污点 trace 影响，仅供对照）
├── e2e-mvp-report-v2.tar.gz     — 第二次 verify（干净窗口 + intent oracle，正式交付）
└── e2e-mvp-report-v2/           — 解压后的 v2 现场
    ├── xboard.jsonl             — asserter 输出的统一 trace（1561 行）
    ├── intent.jsonl             — 合成 oracle（case-start / set-value / case-end）
    ├── tcp.sim.json             — simctl 的 sim doc（用于 --sim-doc 元信息）
    ├── verify.stdout.log        — asserter verify 标准输出
    └── modbus-tcp-smoke/
        ├── junit.xml            — JUnit 报告（CI 可直接消费）
        ├── summary.json         — 含 findings + timeline（257 KB）
        └── timeline.html        — 可视化时间线（Chrome 打开）
```

## 3. 断言结论（v2 报告）

`verify` 退出码 **非 0**，`passed: false`，共 **2 条 ERROR finding**：

```
[ERROR] L1 rid=e2e_tcp_1_1 ch=http-value: expected value 23 never appeared on http-value in any steady window
[ERROR] L1 rid=e2e_tcp_1_2 ch=http-value: expected value 55 never appeared on http-value in any steady window
```

**这是符合预期的真实差异**：本次 compose 只启用 `HTTP /collect/value` 和 `NATS`，并没有给 xboard
配置 North HTTP `/value` 应用（该通道用的是 North-App 注册表，而非采集内部缓存）。断言引擎正确
识别出 "某个启用通道没有广播到期望值"，证明 L1 可达性判定有效。

未触发的层次反过来证明被测链路正常：

| 层 | 结果 | 含义 |
| --- | --- | --- |
| **L1 (reachability)** | 2× ERROR on `http-value` | 该通道确实没对接（期望行为 → 但 MVP 标红便于提醒） |
| **L2 (value equality)** | 0 finding | `http-collect` 和 `nats` 稳态期内值始终 = 23 / 55（oracle 命中） |
| **L4 (xbTsMs monotonic)** | 0 finding | xboard 自报时间戳按采集顺序单调非减 |
| **L5 (cross-channel parity)** | 0 finding | `http-collect` 与 `nats` 同一 rid 同一时刻值一致（±1.5s 窗口） |

> MVP 第二轮迭代如果想让 `passed=true`，两种方式：
>  1. 在 xboard 里启用 North HTTP `/value` 应用（对接 `e2e_tcp_1` board），让 `http-value` 通道有值；
>  2. 或在 asserter 执行时加 `--require-channels=http-collect,nats`（需新增 CLI flag），告诉引擎
>     "http-value 本用例不强制"。推荐走 **方式 1** 继续扩展覆盖面。

## 4. 关键事件证据（节选）

- `http-collect` 稳态样本（每 500ms 两点）：
  ```json
  {"ts":1776767204.617,"src":"http-collect","rid":"e2e_tcp_1_1","value":"23","quality":0,"status":1,...}
  {"ts":1776767204.617,"src":"http-collect","rid":"e2e_tcp_1_2","value":"55","quality":0,"status":1,...}
  ```
- `nats` 稳态样本（每 60s 一次，每次 fan-out 2 点）：
  ```json
  {"ts":1776767204.743,"src":"nats","rid":"e2e_tcp_1_1","value":23,"topic":"xboard",...}
  {"ts":1776767204.743,"src":"nats","rid":"e2e_tcp_1_2","value":55,"topic":"xboard",...}
  ```
- `http-value` 稳态样本：0 条带 value（全部 `xboard 201: device not load or load failed`） —
  即 L1 认定"通道未覆盖到期望值"的原始证据。

详见 `e2e-mvp-report-v2/xboard.jsonl` + `summary.json::timeline`。

## 5. 复现该 run 的最小命令集

在 `D:/project/cpp/xboard.v2` 仓库根目录下运行：

```powershell
# 前提：compose 栈仍在远端运行（`docker ps` 能看到 e2e-xboard / e2e-nats / e2e-simctl-tcp / e2e-asserter）
python e2e\.run\local\ssh_exec.py run-file e2e\.run\local\tmp_finish_verify.sh
python e2e\.run\local\ssh_exec.py get /tmp/e2e-mvp-report-v2.tar.gz `
  e2e\.run\artifacts\modbus-tcp-smoke\e2e-mvp-report-v2.tar.gz
```

若 compose 栈被清掉，先 `remote-bootstrap.sh` 重建。
详细步骤见 `e2e/E2E-MVP落地执行说明书.md` 对应章节。

## 6. 尚待事项

| ID | 内容 | 备注 |
| --- | --- | --- |
| `plan-rtu` | 为 `xboard:2.5.4` 找到无 apk 的虚拟串口方案（静态 `socat` 或宿主机 `/dev/pts` 直通） | 已识别根因，待设计 |
| `expose-http-value` | 在 compose 里给 xboard 加 North HTTP `/value` 应用，让 L1 在该通道也绿 | 属于 asserter 覆盖完备性 |
| `ingest-sim-trace` | 把 simctl 的 `/var/log/simctl` 卷接入 asserter，让 L2 的 oracle 从真实 sim trace 拿 | 当前用合成 intent 代替 |

以上 3 项如果本轮评审通过，建议下一轮 MVP 迭代时并行推进。
