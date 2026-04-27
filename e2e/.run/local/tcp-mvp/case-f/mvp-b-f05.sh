#!/usr/bin/env bash
# MVP-B-F05 — 网络分区 (iptables DROP)
#
# e2e-netjuggler (shares xboard's netns) installs a firewall rule that
# silently drops xboard→simctl-TCP traffic on port 5020. simctl stays
# happy; xboard times out, status flips non-1; we revert the rule and
# xboard should reconnect + flip back.
#
# This is the canonical "link dead, both ends alive" case. It's also
# the one already validated end-to-end by the compose-expand smoke —
# this script just formalises it as a JUnit-producing testcase.

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-f05
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-15}
FAULT=${FAULT:-45}
RECOVERY=${RECOVERY:-25}
SLA_FAULT=${SLA_FAULT:-15}

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "F-05 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_net_drop "$BOARD_FAULT"
fault_on_rel=$BASELINE
_log "F-05 fault ${FAULT}s (iptables DROP on $BOARD_FAULT)"
sleep "$FAULT"

fault_net_revert "$BOARD_FAULT"
fault_off_rel=$((BASELINE + FAULT))
_log "F-05 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under F-05"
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
