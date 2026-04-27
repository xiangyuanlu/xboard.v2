#!/usr/bin/env bash
# tcp-mvp/run-all.sh — one-shot orchestration for the Modbus TCP MVP battery
# on the env-dev docker compose stack.
#
# Order is deliberate:
#   1. A-class (smoke)  → proves baseline collect loop is healthy.
#   2. F-class (fault)  → steady-state flip to non-1 under obvious faults.
#   3. J-class (jitter) → in-band noise must NOT flip status (3-retry buffer).
#   4. R-class (recovery/isolation) → self-heal latency + compound isolation.
#
# Each case writes per-case artefacts under
#   /tmp/tcp-mvp/<case>/                   working dir (intent, trace, reports)
#   /root/e2e-run/artifacts/tcp-mvp/<case> archive (preserved across runs)
#
# After the sequence completes, all per-case JUnits are merged into
#   /root/e2e-run/artifacts/tcp-mvp/junit-aggregate.xml
# so CI has a single file to pick up.
#
# Usage (on env-dev):
#   cd /root/e2e-run && bash tcp-mvp/run-all.sh
#
# Exit code: non-zero if ANY case reported failure. The run never aborts
# early — we always run every case so CI sees the full picture per
# invocation (otherwise later flakes stay hidden).

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/lib.sh"

ARTIFACT_ROOT=${TCPMVP_ARTIFACTS_ROOT:-/root/e2e-run/artifacts/tcp-mvp}

A_CASES=(
  "$SCRIPT_DIR/case-a/mvp-a-01.sh:mvp-a-01"
  "$SCRIPT_DIR/case-a/mvp-a-02.sh:mvp-a-02"
)
F_CASES=(
  "$SCRIPT_DIR/case-f/mvp-b-f05.sh:mvp-b-f05"
  "$SCRIPT_DIR/case-f/mvp-b-f04.sh:mvp-b-f04"
  "$SCRIPT_DIR/case-f/mvp-b-f01.sh:mvp-b-f01"
  "$SCRIPT_DIR/case-f/mvp-b-f03.sh:mvp-b-f03"
)
J_CASES=(
  "$SCRIPT_DIR/case-j/mvp-b-j02.sh:mvp-b-j02"
  "$SCRIPT_DIR/case-j/mvp-b-j01.sh:mvp-b-j01"
  "$SCRIPT_DIR/case-j/mvp-b-j04.sh:mvp-b-j04"
)
R_CASES=(
  "$SCRIPT_DIR/case-r/mvp-b-r01.sh:mvp-b-r01"
  "$SCRIPT_DIR/case-r/mvp-b-r02.sh:mvp-b-r02"
)

# Ensure asserter trace is a fresh, open fd (survives per-case docker cp).
_log "restart asserter so trace fd is known-good"
docker restart e2e-asserter >/dev/null
sleep 3

# Also force-rebind netjuggler even if stack looks warm. lib.sh's
# ensure_netjuggler_bound does this on demand inside fault_net_*, but
# running it up-front makes ci logs less confusing on the first netwrk
# injection point.
ensure_netjuggler_bound

overall_rc=0
FAILED_CASES=()

_run_case() {
  local spec=$1
  local path="${spec%%:*}"
  local id="${spec##*:}"
  _log ">>>>>>>>> $id"
  bash "$path"
  local rc=$?
  if [[ $rc -ne 0 ]]; then
    overall_rc=$rc
    FAILED_CASES+=("$id")
  fi
  _log "<<<<<<<<< $id exit=$rc"
}

for spec in "${A_CASES[@]}"; do _run_case "$spec" ; done
for spec in "${F_CASES[@]}"; do _run_case "$spec" ; done
for spec in "${J_CASES[@]}"; do _run_case "$spec" ; done
for spec in "${R_CASES[@]}"; do _run_case "$spec" ; done

_log "merging JUnit → $ARTIFACT_ROOT/junit-aggregate.xml"
python3 "$TCPMVP_TOOLS_DIR/merge_junit.py" \
  --in-dir "$ARTIFACT_ROOT" \
  --out "$ARTIFACT_ROOT/junit-aggregate.xml" \
  || _log "WARN: merge_junit.py returned non-zero"

_log "run-all done; failing cases: ${FAILED_CASES[*]:-none}"
exit "$overall_rc"
