#!/usr/bin/env bash
# MVP-B-F03 — 对端进程崩溃 (kill -9 等价)
#
# simctl-tcp on e2e_tcp_1 is violently torn down (`docker stop -t 0`,
# which sends SIGKILL after 0s grace — see lib.sh for why we avoid
# `docker kill` under `restart: unless-stopped`). xboard should see an
# abrupt TCP RST (Linux kernel sends RST on abort), and the driver must
# flip status non-1 within status_rule.
#
# Difference from F-01: F-01 does a graceful shutdown (FIN), F-03 does a
# crash (RST). From xboard's read() perspective both surface as EOF/error
# within the next scan cycle, so the assertion is identical — but the
# two cases exercise distinct kernel paths inside xboard.

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-f03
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

_log "F-03 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_container_kill9 "$BOARD_FAULT"
fault_on_rel=$BASELINE
_log "F-03 fault ${FAULT}s (SIGKILL on $BOARD_FAULT simctl)"
sleep "$FAULT"

fault_container_start "$BOARD_FAULT"
fault_off_rel=$((BASELINE + FAULT))
_log "F-03 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under F-03"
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
