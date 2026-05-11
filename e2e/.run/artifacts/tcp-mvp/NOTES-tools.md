# tools 完成记录（2026-04-21）

新增 `e2e/.run/local/tcp-mvp/tools/` 下三个独立可用的 Python 工具，**零第三方依赖**（stdlib only），远端冒烟通过。

| 工具 | 角色 | 输出 |
|---|---|---|
| `status_verdict.py` | 按时间窗检查 `status` 字段分布，判定健康/故障 | `<out-dir>/junit.xml` + `<out-dir>/summary.json` |
| `synth_intent.py` | 把声明式 timeline 翻成 `intent.jsonl`（A 类 & Go testcase 反哺） | `intent.jsonl` |
| `merge_junit.py` | 把多个 case 的 JUnit XML 聚合成 `<testsuites>` 汇总 | `<out>.xml` |

## 与 lib.sh / asserter 的关系

```
┌── intent.jsonl ────────── synth_intent.py (spec)  OR  lib.sh:_emit_intent (inline)
│
├── xboard.jsonl ────────── asserter (live) → docker cp → case_end slice
│
├── asserter verify ─────── L1/L2/L4/L5 值&可达性 → reports/<case>/junit.xml
├── status_verdict.py ───── status 窗口判据       → reports/<case>-status/junit.xml
│
└── merge_junit.py ──────── 所有 junit.xml → junit-roll-up.xml（给 CI）
```

## status_verdict.py 语义要点

**Spec 语法**：`"label=tA:tB ==N | label2=tA:tB !=N | ..."`

- `tA:tB`：**相对于 case-start 的秒数**（case-start 从 intent.jsonl 中第一条 `case-start` 事件读出；或 `--case-start <epoch>` 显式给）。
- `==N` / `!=N`：窗口内每一条带 `status` 字段的事件都必须满足该谓词，否则该窗口 FAIL。
- 窗口内必须有 ≥1 条带 status 的样本；全静默 = FAIL（`no status samples`）。
- `--channels` 默认 `http-collect,nats`（xboard 唯一确实在 payload 里带 status 的两路）。
- `--rids` 可选；不给就判所有出现过 status 的 rid。

**典型用法**：

```bash
# F05（网络分区）：fault 窗口必须翻掉 status=1
python3 status_verdict.py \
  --trace xboard.jsonl --intent intent.jsonl \
  --case mvp-b-f05 --out-dir reports/mvp-b-f05-status \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "baseline=0:18 ==1 | fault=35:65 !=1 | recovery=75:120 ==1"

# R02（不连坐）：对 e2e_tcp_2 整个 case 都必须 ==1
python3 status_verdict.py \
  --trace xboard.jsonl --intent intent.jsonl \
  --case mvp-b-r02 --out-dir reports/mvp-b-r02-status \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:120 ==1"
```

## 关键发现（对 `backfill-sla` TODO 的反哺）

用 smoke 的实测 trace 跑工具，暴露出一条实打实的 SLA 信号。smoke 的 fault 区间 `fault=25:43`（= fault-on 之后 +5s 起）在 **所有 84 个样本里 status 仍然 = 1**。根因：xboard 的状态翻转链路是

```
TCP SYN DROP
  └─ read_timeout(3s) × retry_times(3) = 9s
     └─ status_rule=1;param=3 再要 3 个"连续失败的读周期" ≈ 再 3×limit_interval(1s)
        └─ 翻 status=0
```

所以 fault 窗口的起点**至少要 fault-on +12s**，保险起见 +15s。这把 `E2E-MVP.md` 里的 `<SLA_FAULT_SEC>` 占位值锁定在 **15s**（与 compose-expand 阶段 iptables probe 观察一致）。

对应的 F 类用例 spec 应该写成：

```
"baseline=0:18 ==1 | fault=35:60 !=1 | recovery=75:120 ==1"
                      ^^^^
                      fault-on 在 t=20s，+15s = t=35s 是判翻转的最早点
```

**这条教训直接影响 case-f/j/r 脚本的窗口参数**。

## synth_intent.py 语义要点

两种使用方式：

1. **Flag-driven**（bash / shell 里用，一次调用生成完整文件）：

    ```bash
    python3 synth_intent.py --case mvp-a-01 --anchor now \
      --out /tmp/tcp-mvp/mvp-a-01/intent.jsonl \
      --expect e2e_tcp_1_1=23 \
      --expect e2e_tcp_1_2=55 \
      --event 'case-start@0' \
      --event 'case-end@30'
    ```

2. **Spec-driven**（Go testcase / pipelined 场景，结构化复杂 timeline）：

    ```json
    {
      "case": "mvp-a-01",
      "anchor": "now",
      "expects": [{"rid": "e2e_tcp_1_1", "value": 23}],
      "events": [
        {"t": 0,  "event": "case-start"},
        {"t": 30, "event": "fault-on",  "rid": "e2e_tcp_1",
                  "extra": {"type": "container-stop"}},
        {"t": 45, "event": "fault-off", "rid": "e2e_tcp_1",
                  "extra": {"type": "container-stop"}},
        {"t": 90, "event": "case-end"}
      ]
    }
    ```

输出 schema 与 `lib.sh:_emit_intent` 完全一致，asserter 端无需任何改动。

## merge_junit.py 语义要点

- 递归扫 `--in-dir` 下所有 `junit.xml`，把每个 `<testsuite>` 原样塞进顶层 `<testsuites>`，并把 suite 的 `name` 加上相对路径前缀避免重名。
- totals 重新计算（不信任叶子节点的汇总属性），可靠。
- 依赖 `xml.etree.ElementTree`（py3.9+，远端 alpine glibc 镜像已内置）。
- 退出码：无 failure/error → 0；否则 1（给 `run-all.sh` 判定用）。

## 后续

- `case-a/f/j/r` 会把 `run_status_verdict` 作为每个用例的第二条判据并列 `run_verify` 使用。
- 当 `run-all.sh` 把所有 case 跑完后，终结段调 `merge_junit.py` 产出 `junit-roll-up.xml`。
- 若以后要把 status 判据迁到 Go（asserter 的一个 L 层），`status_verdict.py` 作为参考实现仍留存可跑的版本。
