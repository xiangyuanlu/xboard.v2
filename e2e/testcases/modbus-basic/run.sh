#!/usr/bin/env bash
# run.sh boots every sidecar the modbus-basic case needs, runs the Go
# test, then tears them down. The test itself is declarative — it only
# drives simctl via harness; all the process lifecycle lives here.
#
# Required on PATH:
#   go, simctl (build: cd e2e/simulators && go build -o $PWD/bin/simctl ./cmd/simctl)
# The xboard binary is launched against the modbus tcp endpoint and
# publishes to an MQTT broker + NATS server reachable at default ports.

set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$HERE/../../.." && pwd)"
WORK_DIR="${WORK_DIR:-$HERE/work}"
ASSERT_MODE="${ASSERT_MODE:-ci}"

mkdir -p "$WORK_DIR"
SIM_TRACE="$WORK_DIR/sim.jsonl"
XB_TRACE="$WORK_DIR/xboard.jsonl"
INTENT_TRACE="$WORK_DIR/intent.jsonl"
REPORTS_DIR="$WORK_DIR/reports"
: > "$SIM_TRACE"
: > "$XB_TRACE"
: > "$INTENT_TRACE"

SIM_DOC="$HERE/modbus-basic.sim.json"

# ---- Sidecar 1: simctl (Modbus over TCP) ------------------------------
SIMCTL_BIN="${SIMCTL_BIN:-$REPO_ROOT/e2e/simulators/bin/simctl}"
if [[ ! -x "$SIMCTL_BIN" ]]; then
  echo "building simctl..."
  (cd "$REPO_ROOT/e2e/simulators" && go build -o "$SIMCTL_BIN" ./cmd/simctl)
fi

"$SIMCTL_BIN" modbus \
  --config-file "$REPO_ROOT/e2e/simulators/configs/modbus.yaml" \
  --points "$SIM_DOC" \
  --ctrl-addr 127.0.0.1:7600 \
  --trace-out "$SIM_TRACE" \
  >"$WORK_DIR/simctl.log" 2>&1 &
SIMCTL_PID=$!
trap 'kill $SIMCTL_PID $ASSERT_PID $XBOARD_PID 2>/dev/null || true' EXIT

# Wait for simctl /v1/health to go green (protocol ready).
for i in $(seq 1 30); do
  if curl -sf http://127.0.0.1:7600/v1/health >/dev/null; then break; fi
  sleep 0.3
done

# ---- Sidecar 2: asserter (xboard output capture) ----------------------
ASSERTER_DIR="${ASSERTER_DIR:-$REPO_ROOT/e2e/asserter}"
ASSERTER_BIN="${ASSERTER_BIN:-$ASSERTER_DIR/bin/asserter}"
if [[ ! -x "$ASSERTER_BIN" ]]; then
  echo "building asserter..."
  (cd "$ASSERTER_DIR" && go build -o "$ASSERTER_BIN" ./cmd/asserter)
fi

"$ASSERTER_BIN" start \
  --case modbus-basic \
  --trace-out "$XB_TRACE" \
  --http-base "${XBOARD_HTTP:-http://127.0.0.1:8990}" \
  --http-rid TEMP --http-rid VOLT \
  --mqtt-url "${XBOARD_MQTT:-tcp://127.0.0.1:1883}" \
  --nats-url "${XBOARD_NATS:-nats://127.0.0.1:4222}" \
  >"$WORK_DIR/asserter.log" 2>&1 &
ASSERT_PID=$!

# ---- Sidecar 3: xboard ------------------------------------------------
# Project-specific; expose via XBOARD_CMD. If unset, we assume the user
# has already started xboard manually (common during incremental dev).
if [[ -n "${XBOARD_CMD:-}" ]]; then
  bash -c "$XBOARD_CMD" >"$WORK_DIR/xboard.log" 2>&1 &
  XBOARD_PID=$!
  # Settle time — xboard takes a couple of seconds to reach its
  # BoardManager ready state; tune via XBOARD_WARMUP_MS.
  sleep "${XBOARD_WARMUP_MS:-3}"
fi

# ---- The test drives the scenario and calls asserter verify ----------
export XBOARD_E2E=1
export SIMCTL_URL="http://127.0.0.1:7600"
export WORK_DIR SIM_TRACE XBOARD_TRACE="$XB_TRACE" SIM_DOC ASSERTER_BIN ASSERTER_DIR ASSERT_MODE

(cd "$HERE" && go test -v -count=1 ./...)
TEST_RC=$?

# Make sure xboard traces have been flushed before verify inside t.Cleanup.
sleep 1
exit $TEST_RC
