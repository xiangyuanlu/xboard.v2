#!/usr/bin/env bash
# MVP-A-02 — 非法地址 / 非法功能码 / 越界数据 (Modbus TCP)
#
# Scenario: simctl-TCP on e2e_tcp_1 is forced to reply every frame with a
# Modbus exception (error_rate=10000 basis points = 100%). xboard should:
#   (a) NOT crash
#   (b) stop reporting status=1 for that board while the faults rain in
#   (c) NOT touch the other board (R02-style isolation check)
#   (d) fully recover once the injection is reverted
#
# The simulator's exception_code config decides whether the wire frame
# carries Modbus exception 0x02 (Illegal Data Address) or 0x04 (default,
# ServerDeviceFailure). For the MVP we accept either — xboard's job is
# only to degrade gracefully and log the exception code.
#
# Timeline (seconds relative to case-start):
#
#   0 ─────── 15 ─────── 50 ─────── 70
#   │ baseline │  fault    │ recovery │
#                ^ error_rate=10000 on e2e_tcp_1 via simctl control plane
#
# SLA: xboard needs ~15s to mark status != 1 (see NOTES-tools §Key Findings
# on retry chain). That's why `fault` window in the status spec starts at
# fault-on + 15s, not fault-on + 0s.

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-a-02
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-15}
FAULT=${FAULT:-35}
RECOVERY=${RECOVERY:-20}
SLA_FAULT=${SLA_FAULT:-15}   # see NOTES-tools §Key Findings

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

# --- baseline ----------------------------------------------------------
_log "A-02 baseline ${BASELINE}s"
sleep "$BASELINE"

# --- inject ------------------------------------------------------------
fault_simctl_inject "$BOARD_FAULT" '{"error_rate":10000}'
fault_on_rel=$BASELINE
_log "A-02 fault ${FAULT}s (error_rate=10000 on $BOARD_FAULT)"
sleep "$FAULT"

# --- revert ------------------------------------------------------------
fault_simctl_revert "$BOARD_FAULT"
fault_off_rel=$((BASELINE + FAULT))
_log "A-02 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

# Sanity: xboard must still be running. We check AFTER case_end so the
# xboard-side trace is already captured.
if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard process missing after A-02 — considered crash"
  exit 10
fi

# Core L1/L2 verdict on both boards' positive values.
run_verify http-collect,nats

# Status judgment split per board:
#
#   e2e_tcp_1 must dip (status != 1) by fault-on + SLA_FAULT and recover
#   after fault-off + SLA_FAULT.
#
#   e2e_tcp_2 must stay status = 1 across the ENTIRE case (isolation).

status_fault_start=$((fault_on_rel + SLA_FAULT))
status_fault_end=$((fault_off_rel - 1))  # final second of fault window
status_recovery_start=$((fault_off_rel + SLA_FAULT))
status_recovery_end=$((fault_off_rel + RECOVERY - 1))

# e2e_tcp_1 — fault board
python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusA" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusA" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "baseline=0:$((BASELINE - 2)) ==1 | fault=${status_fault_start}:${status_fault_end} !=1 | recovery=${status_recovery_start}:${status_recovery_end} ==1" \
  || CASE_EXIT=$?

# e2e_tcp_2 — isolation board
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
