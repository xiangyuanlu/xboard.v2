#!/usr/bin/env bash
# common.sh – shared implementation behind every e2e/simulators/<driver>/run.sh.
#
# Per-driver wrappers set DRIVER, DEFAULT_CTRL_ADDR and DEFAULT_PLUGIN_FLAGS
# then `source` this file. All state lives under $RUN_DIR so multiple
# simulators can coexist (pid / log file namespaced by driver).
#
# Contract (see e2e/E2E-前置资产清单.md §2.3):
#
#   run.sh start                  – idempotent launch; prints ctrl addr
#   run.sh stop                   – idempotent shutdown
#   run.sh inject-fault [json]    – POST /v1/inject; JSON body on stdin or arg
#   run.sh inject-fault --revert  – revert to clean state
#   run.sh get-status             – GET /v1/status (pretty-printed)

set -euo pipefail

: "${DRIVER:?common.sh: DRIVER must be set by the wrapper}"

# Allow the wrapper to be called from anywhere; $SIM_ROOT is the
# e2e/simulators directory.
SIM_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RUN_DIR="${SIM_RUN_DIR:-$SIM_ROOT/.run}"
PID_FILE="$RUN_DIR/$DRIVER.pid"
LOG_FILE="$RUN_DIR/$DRIVER.log"
META_FILE="$RUN_DIR/$DRIVER.meta"

# Resolution order for the binary:
#   1. $SIMCTL (explicit override)
#   2. $SIM_ROOT/bin/simctl (prebuilt via scripts/build.sh)
#   3. go run (developer convenience)
SIMCTL="${SIMCTL:-}"
if [[ -z "$SIMCTL" && -x "$SIM_ROOT/bin/simctl" ]]; then
    SIMCTL="$SIM_ROOT/bin/simctl"
fi

CTRL_ADDR="${SIM_CTRL_ADDR:-${DEFAULT_CTRL_ADDR:-:8080}}"
POINTS_FILE="${SIM_POINTS:-}"

mkdir -p "$RUN_DIR"

# --- small helpers ----------------------------------------------------------

log() { echo "[run.sh/$DRIVER] $*" >&2; }
die() { log "error: $*"; exit 1; }

ctrl_url() {
    # Expand :8080 -> http://127.0.0.1:8080
    local addr="$CTRL_ADDR"
    [[ "$addr" == :* ]] && addr="127.0.0.1$addr"
    echo "http://$addr$1"
}

pid_alive() {
    local pid; pid="$(cat "$PID_FILE" 2>/dev/null || true)"
    [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null
}

build_cmd() {
    if [[ -n "$SIMCTL" ]]; then
        printf '%q ' "$SIMCTL"
    else
        printf '%q %q %q %q ' "go" "run" "./cmd/simctl"
    fi
    printf '%q ' "$DRIVER"
    printf '--ctrl-addr %q ' "$CTRL_ADDR"
    [[ -n "$POINTS_FILE" ]] && printf '--points %q ' "$POINTS_FILE"
    # DEFAULT_PLUGIN_FLAGS is a bash array literal in the wrapper.
    if [[ "${#DEFAULT_PLUGIN_FLAGS[@]}" -gt 0 ]]; then
        printf '%q ' "${DEFAULT_PLUGIN_FLAGS[@]}"
    fi
    # Forward extra args from the wrapper ($@).
    if [[ "$#" -gt 0 ]]; then
        printf '%q ' "$@"
    fi
}

# --- subcommands ------------------------------------------------------------

cmd_start() {
    if pid_alive; then
        log "$DRIVER already running (pid=$(cat "$PID_FILE"))"
        return 0
    fi
    local cmd
    cmd="$(build_cmd "$@")"
    log "starting: $cmd"
    # nohup + disown → survives the wrapper exit; logs go to $LOG_FILE.
    ( cd "$SIM_ROOT" && nohup bash -c "$cmd" >"$LOG_FILE" 2>&1 & echo $! >"$PID_FILE" )
    local pid; pid="$(cat "$PID_FILE")"
    log "started pid=$pid, waiting for ctrl plane..."

    wait_healthy || {
        log "simulator did not become healthy; tail of log:"
        tail -n 20 "$LOG_FILE" >&2 || true
        cmd_stop || true
        return 1
    }
    printf 'driver=%s\nctrl=%s\npid=%s\nlog=%s\n' \
        "$DRIVER" "$(ctrl_url /)" "$pid" "$LOG_FILE" | tee "$META_FILE"
}

wait_healthy() {
    local deadline=$(( $(date +%s) + 10 ))
    while (( $(date +%s) < deadline )); do
        if curl -fsS -m 1 "$(ctrl_url /v1/health)" >/dev/null 2>&1; then
            return 0
        fi
        pid_alive || return 1
        sleep 0.1
    done
    return 1
}

cmd_stop() {
    if [[ ! -f "$PID_FILE" ]]; then
        log "no pid file; nothing to stop"
        return 0
    fi
    local pid; pid="$(cat "$PID_FILE")"
    # Prefer the control-plane shutdown so background ticks can drain.
    curl -fsS -X POST -m 1 "$(ctrl_url /v1/shutdown)" >/dev/null 2>&1 || true
    # Graceful SIGTERM as a fallback for simulators that don't honour the
    # HTTP path yet.
    if kill -0 "$pid" 2>/dev/null; then
        kill -TERM "$pid" 2>/dev/null || true
    fi
    # Hard kill after 3 s.
    for _ in $(seq 1 30); do
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if kill -0 "$pid" 2>/dev/null; then
        log "forcing SIGKILL on pid=$pid"
        kill -KILL "$pid" 2>/dev/null || true
    fi
    rm -f "$PID_FILE" "$META_FILE"
    log "stopped"
}

cmd_inject_fault() {
    if [[ "$#" -gt 0 && "$1" == "--revert" ]]; then
        curl -fsS -X POST -H 'Content-Type: application/json' \
            "$(ctrl_url /v1/inject/revert)"
        echo
        return 0
    fi
    local body
    if [[ "$#" -gt 0 ]]; then
        body="$1"
    else
        body="$(cat)"
    fi
    curl -fsS -X POST -H 'Content-Type: application/json' \
        -d "$body" "$(ctrl_url /v1/inject)"
    echo
}

cmd_get_status() {
    if pid_alive; then
        curl -fsS "$(ctrl_url /v1/status)" | pretty_json
    else
        echo '{"running": false, "driver": "'"$DRIVER"'"}'
    fi
}

pretty_json() {
    if command -v jq >/dev/null 2>&1; then
        jq .
    elif command -v python3 >/dev/null 2>&1; then
        python3 -m json.tool
    else
        cat
    fi
}

main() {
    local sub="${1:-}" ; shift || true
    case "$sub" in
        start)        cmd_start "$@" ;;
        stop)         cmd_stop "$@" ;;
        inject-fault) cmd_inject_fault "$@" ;;
        get-status)   cmd_get_status "$@" ;;
        "")           die "usage: $0 {start|stop|inject-fault|get-status} [args...]" ;;
        *)            die "unknown subcommand: $sub" ;;
    esac
}

main "$@"
