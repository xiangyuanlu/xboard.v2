#!/usr/bin/env bash
# MVP-B-J04 — 复合扰动（延迟+抖动+少量异常帧），综合稳健性
#
# Inject delay_ms=600 + jitter_ms=300 + error_rate=1500 到 e2e_tcp_1 的
# simctl，持续 60s。
#   - 延迟均值 600ms, 99.7 % 落在 [0, 1500] ms，小于 3s timeout
#   - 每次响应 15 % 概率变成 Modbus exception 帧；连续 3 次异常概率 0.34 %
#
# 这两种扰动叠加下，xboard 的 3 次重试缓冲仍应能吸收绝大多数抖动，
# status 应保持 ==1。
#
# 本例是 J01 和 J02 的叠加验证，主要证明多源扰动不会产生病态共振。
#
# Oracle:
#   - e2e_tcp_1:  baseline ==1 → recovery ==1
#   - e2e_tcp_2:  全程 ==1 (不连坐)

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-j04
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

_log "J-04 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_simctl_inject "$BOARD_FAULT" '{"delay_ms":600,"jitter_ms":300,"error_rate":1500}'
stress_on_rel=$BASELINE
_log "J-04 stress ${STRESS}s (composite: delay+jitter+error on $BOARD_FAULT)"
sleep "$STRESS"

fault_simctl_revert "$BOARD_FAULT"
stress_off_rel=$((BASELINE + STRESS))
_log "J-04 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under J-04"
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
