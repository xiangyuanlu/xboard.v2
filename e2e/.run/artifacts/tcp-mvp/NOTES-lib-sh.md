# lib-sh 完成记录（2026-04-21）

`e2e/.run/local/tcp-mvp/lib.sh` 封装了 A/F/J/R 四类用例脚本共用的原语；冒烟脚本 `tcp-mvp/smoke-lib.sh` 贯穿 `case_init → expect → fault_net_drop → fault_net_revert → case_end → run_verify → archive_case` 的全链路，远端实测 `CASE OK tcp-mvp-smoke`，0 findings。

## 输出与契约

- `intent.jsonl`：每个 case 独立一份，JSONL；事件类型 `case-start / expect / fault-on / fault-off / case-end`；`ts` 为 UTC 秒（`float`），与 asserter 的 `xboard.jsonl` 保持同一时间基准。
- `xboard.jsonl`：**不再在 case_init 时 truncate** 容器内的活跃 trace；case_end 直接 `docker cp` 出完整 trace，然后用 python 做一次 `ts >= CASE_START_EPOCH` 切片，得到 per-case trace。
- `reports/<case-id>/`：asserter 产出的 JUnit + summary.json，由 `run_verify` 拷回宿主机。
- `/root/e2e-run/artifacts/tcp-mvp/<case-id>/`：`archive_case` 归档最终交付物。

## 关键决策与坑

### 1. 不 truncate asserter 的 trace 文件

第一版实现用 `docker exec e2e-asserter sh -c ': > /work/xboard.jsonl'` 在每个 case 开始时清空 trace。远端复现显示：该写法在 asserter 容器的 `sh` 实现上等价于 **`unlink` + 重新 `open(O_CREAT)`**，并非 `O_TRUNC`。结果：

```
l-wx------ 1 root root 64 Apr 21 13:11 7 -> /work/xboard.jsonl (deleted)
pos: 827877
```

asserter 进程（写 fd）仍然指向已 unlink 的旧 inode，继续 append；`docker cp` 看到的是**新的、空的**同名文件。整个 case 的 trace 永远是 0 字节。

**修复**：彻底不动 asserter 的文件。`case_init` 仅记录 `CASE_START_EPOCH`，`case_end` 时 `docker cp` 出全量 trace 后用 python 按时间切片。副产物更好——多个 case 背靠背跑时 asserter 从不重启、不中断、不丢帧。

### 1.5 run_verify 不能把 per-case trace 写回 `/work/xboard.jsonl`

第一版 `run_verify` 里为了让 asserter 验证的是 per-case 切片，把宿主机上的 `$CASE_TRACE` 直接 `docker cp` **覆盖**到 `/work/xboard.jsonl`。这和 §1 的症状完全一样：`docker cp host:file container:/path` 在目标存在时是 `unlink + 新 inode`，asserter 的写 fd 再一次指向 deleted inode，后续 case 全部掉进 0 字节泥坑。

**修复**：`run_verify` 把每个 case 的 trace / intent 拷贝到独立的 `/work/cases/<case-id>/{xboard,intent}.jsonl`，asserter 只读这一份；活 trace `/work/xboard.jsonl` 任何时候都不触碰。对应 `verify --xboard-trace` / `--intent` / `--reports-dir` 都指向 `/work/cases/<case-id>/…`。

### 2. NATS 推送间隔与 L1 steady-window 的配合

xboard 的 `collect_ke.json#publish.pushInterval` 原是 **60 秒**；smoke case 总时长只有 ~70 秒，e2e_tcp_2（全程无故障）在该窗口内只有 **1 条** nats 事件，落点随机，极易游走到 L1 SteadyWindow 的边缘，导致 `expected value 90 never appeared on nats` 误报。

**修复**：`deploy/configs/collect_ke.json` 新增 `"_comment_pushInterval"` 注释，把 `pushInterval` 调为 **2 秒**（仅对 E2E 环境生效，生产保持默认 60s 不变）。重启 xboard 后实测：每 10s 窗口每个板子的每个点位都能拿到 ≥4 条 nats 事件，smoke L1 0 findings。

### 3. 一次性 restart asserter

首次采纳新 lib.sh 前，**必须先 `docker restart e2e-asserter`** 一次，把上一轮留下的"悬空 fd 指向 deleted inode"状态清掉。`tmp_run_smoke_lib.sh` 已经把这一步固化进驱动脚本的前置段。

## API 快查表

| 函数 | 语义 |
|---|---|
| `case_init <id>` | 建目录、清 intent、记录 start epoch、emit `case-start` |
| `expect_steady_value <rid> <value>` | emit `expect`（L1 oracle） |
| `fault_net_drop <board>` / `fault_net_revert <board>` | netjuggler iptables（xboard→simctl TCP:5020） |
| `fault_netem <spec>` / `fault_netem_revert` | `tc qdisc add/del root netem …` |
| `fault_container_stop/start/kill9/pause/unpause <board>` | 容器层故障（A 类 F01/F03/F04） |
| `fault_simctl_inject <board> '<json>'` / `fault_simctl_revert <board>` | 协议层故障（J 类 error_rate / delay / malform） |
| `case_end` | emit `case-end`、cp trace、按 start epoch 切片 |
| `run_verify <require-channels>` | 调 asserter verify；默认白名单 `http-collect,nats` |
| `run_status_verdict "<spec>"` | 占位，等 `tools` TODO 落地 status_verdict.py |
| `archive_case` | 归档到 `$TCPMVP_ARTIFACTS_ROOT/<case-id>/` |
| `case_exit` | 以累计的 CASE_EXIT 退出（run_verify 的退出码会累计进来） |

## smoke 产出（远端 /root/e2e-run/artifacts/tcp-mvp/tcp-mvp-smoke/）

```
intent.jsonl        8 行（start/4 expect/fault-on/fault-off/end）
xboard.jsonl      982 行（4 通道 × 2 板 × 4 点位的 70 秒片）
reports/tcp-mvp-smoke/junit.xml
reports/tcp-mvp-smoke/summary.json   passed=true
```

## 后续待落项

- `tools` TODO：`status_verdict.py`（把 `fault-on/fault-off` 窗口内的 `status` 分布与"健康=1 / 故障=0 或 255"做判定，产 JUnit）+ `synth_intent.py`（A/J 类更结构化的 intent 生成器）+ `merge-junit.py`（多 case 聚合）。
- `case-a/f/j/r` TODO：按 `e2e/E2E-MVP.md` 的场景矩阵逐一落脚本，先跑 A-01 / B-F05 / B-R02 这三条骨干。
- `backfill-sla` TODO：从首轮实测 trace 里回填 `E2E-MVP.md` 的 `<SLA_FAULT_SEC>`（当前经验值 15s）和 J 类 ratio 阈值。
