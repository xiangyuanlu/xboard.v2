#!/usr/bin/env bash
# MVP-B-F04 — 对端冻结 (docker pause, TCP half-open)
#
# This is the historical pain point called out in §3.17.2 of the MVP
# plan: simctl's process is SIGSTOPped (via `docker pause`), but the
# underlying TCP socket stays OPEN on the kernel side. No FIN, no RST,
# no ICMP. xboard's read() is the only thing that can notice — if it
# doesn't honour the application-level timeout correctly, the driver
# hangs indefinitely and status stays stuck at 1.
#
# xboard's configured `timeout=3000` + `status_rule=1;param=3` means it
# should fail to read at most 3 × ~3s = 9s after injection, then flip
# status. We give it a 15s SLA buffer before asserting `status != 1`.
#
# Because half-open can be subtle, the fault window is intentionally
# longer than F01/F03 (60s vs 45s) — we want 4 full status-rule cycles
# to land inside the assertion window.

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-f04
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-15}
FAULT=${FAULT:-60}
RECOVERY=${RECOVERY:-25}
SLA_FAULT=${SLA_FAULT:-15}

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "F-04 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_container_pause "$BOARD_FAULT"
fault_on_rel=$BASELINE
_log "F-04 fault ${FAULT}s (docker pause on $BOARD_FAULT simctl — half-open TCP)"
sleep "$FAULT"

fault_container_unpause "$BOARD_FAULT"
fault_off_rel=$((BASELINE + FAULT))
_log "F-04 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under F-04"
  exit 10
fi

run_verify http-collect,nats

status_fault_start=$((fault_on_rel + SLA_FAULT))
status_fault_end=$((fault_off_rel - 1))
status_recovery_start=$((fault_off_rel + SLA_FAULT))
status_recovery_end=$((fault_off_rel + RECOVERY - 1))

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusA" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusA" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "baseline=0:$((BASELINE - 2)) ==1 | fault=${status_fault_start}:${status_fault_end} !=1 | recovery=${status_recovery_start}:${status_recovery_end} ==1" \
  || CASE_EXIT=$?

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusB" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusB" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:$((BASELINE + FAULT + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

archive_case
case_exit
