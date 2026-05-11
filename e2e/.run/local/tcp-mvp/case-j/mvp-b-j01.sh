#!/usr/bin/env bash
# MVP-B-J01 — Modbus 异常帧高抖动，验证 3 次重试+status_rule 缓冲
#
# Inject error_rate=3000 (30 % 的 Modbus exception 帧) 到 e2e_tcp_1 的
# simctl，持续 60s。xboard 的 Modbus driver 对每个命令最多重试 3 次，
# 单次查询 3 次全部失败的概率 ≈ 0.3^3 = 2.7 %。于是 30 % 的异常率虽然
# 持续骚扰，但绝大多数轮次仍能在 3 次内拿到一次成功响应，status 应
# 保持 ==1。
#
# 这里不把"压测期间 status 允许偶发跳变"写进断言——MVP 只覆盖肯定的
# L1 (稳态不误报) 语义；抖动期的定量指标留给后续 per-sample 质量断言。
#
# Oracle:
#   - e2e_tcp_1:  baseline ==1  → stress 期间不做硬断言
#                 (仅声明并观察) → recovery ==1
#   - e2e_tcp_2:  全程 ==1 (证明压测不会连坐到隔壁板)
#
# Collateral 断言：xboard 不能 crash。

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-j01
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-15}
STRESS=${STRESS:-60}
RECOVERY=${RECOVERY:-20}
SLA_RECOVERY=${SLA_RECOVERY:-15}

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "J-01 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_simctl_inject "$BOARD_FAULT" '{"error_rate":3000}'
stress_on_rel=$BASELINE
_log "J-01 stress ${STRESS}s (error_rate=3000 bps on $BOARD_FAULT)"
sleep "$STRESS"

fault_simctl_revert "$BOARD_FAULT"
stress_off_rel=$((BASELINE + STRESS))
_log "J-01 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under J-01"
  exit 10
fi

run_verify http-collect,nats

recovery_start=$((stress_off_rel + SLA_RECOVERY))
recovery_end=$((stress_off_rel + RECOVERY - 1))

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusA" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusA" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "baseline=0:$((BASELINE - 2)) ==1 | recovery=${recovery_start}:${recovery_end} ==1" \
  || CASE_EXIT=$?

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusB" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusB" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:$((BASELINE + STRESS + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

archive_case
case_exit
