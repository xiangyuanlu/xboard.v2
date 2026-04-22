#!/usr/bin/env bash
# Minimal lib.sh driver: exercises every primitive except run_status_verdict
# (which lands with the tools/ todo). Useful as a smoke-test before we start
# writing real case scripts.

set -uo pipefail

# Allow executing either from repo root or /root/e2e-run/tcp-mvp.
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/lib.sh"

CASE=tcp-mvp-smoke

case_init "$CASE"
expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

# Let the live stack generate 20s of baseline trace before we start messing
# with it. SteadyWindows default cold-boot is ~11s.
sleep 20

# Fault inject: drop xboard→simctl-tcp traffic. e2e_tcp_2 should stay green.
fault_net_drop e2e_tcp_1
sleep 25

# Revert.
fault_net_revert e2e_tcp_1
sleep 25

case_end

# Verify against http-collect + nats (http-value cache is not populated in
# this stack; --require-channels silences that channel).
run_verify http-collect,nats

archive_case

# Dump the produced intent + first asserter verdict to stdout for review.
echo
echo "=== intent.jsonl ==="
cat "$CASE_INTENT"
echo
echo "=== summary.json ==="
cat "$CASE_REPORTS/$CASE_ID/summary.json" | head -c 2000 || true
echo

case_exit
