#!/usr/bin/env bash
# MVP-B-R01 — 故障自愈，明确量化"检测延迟"与"自愈延迟"
#
# 与 F 系列的差别：F 系列只确认「fault 期间 status 不为 1」「recovery
# 结束时回到 1」；R01 进一步"量化"xboard 的故障检测与自愈响应时间，
# 并对 SLA 生成独立 JUnit 断言：
#
#   - fault_detect_s  = 第一条 status != 1 的样本与 fault-on 的差
#   - recovery_s      = 恢复后第一条 status == 1 的样本与 fault-off 的差
#
# 故障形态选最接近真实生产的"对端电源拔掉"：docker stop simctl。
# 这个与 F01 共享故障源，但 R01 的判据强调延迟而非状态分布。

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-r01
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-10}
FAULT=${FAULT:-40}
RECOVERY=${RECOVERY:-30}
SLA_FAULT=${SLA_FAULT:-15}
SLA_RECOVERY=${SLA_RECOVERY:-20}

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "R-01 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_container_stop "$BOARD_FAULT"
_log "R-01 fault ${FAULT}s (docker stop on $BOARD_FAULT simctl)"
sleep "$FAULT"

fault_container_start "$BOARD_FAULT"
_log "R-01 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under R-01"
  exit 10
fi

run_verify http-collect,nats

python3 "$TCPMVP_TOOLS_DIR/self_heal_timing.py" \
  --case "${CASE}-timing" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-timing" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --sla-fault "$SLA_FAULT" --sla-recovery "$SLA_RECOVERY" \
  || CASE_EXIT=$?

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-isolation" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-isolation" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:$((BASELINE + FAULT + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

archive_case
case_exit
