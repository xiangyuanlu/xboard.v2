#!/usr/bin/env bash
# MVP-A-01 — 正向闭环 (Modbus TCP)
#
# Scenario: e2e-xboard + two modbus TCP simulators running clean for 30s.
# Every rid on both boards must converge to its expected engineering value
# on http-collect AND nats, and the per-spot status must stay == 1 for the
# whole window (no transient flakes).
#
# Oracles:
#   L1/L2 (asserter verify)  — value oracle on http-collect, nats
#   status_verdict.py         — status == 1 across the whole case
#
# Inputs: none (relies on the e2e-xboard-smoke stack being up — see
# deploy/docker-compose.yaml). Does NOT reset asserter: it only reads its
# live trace and slices the case window post-hoc.

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-a-01
STEADY_SEC=${STEADY_SEC:-30}

case_init "$CASE"

# Ground truth: every rid on both boards reports its sim value after
# xboard's 0.1 scale.
expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "A-01 baseline window ${STEADY_SEC}s"
sleep "$STEADY_SEC"

case_end
run_verify http-collect,nats

# status must stay healthy the whole case.
run_status_verdict "steady=0:${STEADY_SEC} ==1"

archive_case
case_exit
