#!/usr/bin/env sh
# Entry point for the xboard-e2e container.
#
# Lifecycle:
#   1. Wait a couple of seconds so companion services (e2e-nats,
#      e2e-simctl-tcp) have time to open their sockets.
#   2. If the RTU sim is requested (default: enabled), create a socat-
#      backed PTY pair (/tmp/ptyA ↔ /tmp/ptyB) and launch simctl on /tmp/ptyA.
#      xboard will open /tmp/ptyB via `transfer=ComTransfer;com=/tmp/ptyB;...`.
#   3. Exec xboard.v2 as PID 1's child so its stdout streams via docker logs.

set -eu

LOG_PREFIX="[e2e-xboard]"
log() { printf '%s %s\n' "$LOG_PREFIX" "$*"; }

# Sanity: ensure required configs exist.
for f in xboard.json env.json apps.json collect_ke.json north.json norths.json \
         file.json api.json process.json processors.json resources.json agents.json; do
    if [ ! -f "/opt/app/config/$f" ]; then
        log "FATAL: /opt/app/config/$f missing"
        exit 2
    fi
done

# Sanity: ensure xtemplate xlsx for the enabled boards exist.
for f in e2e_tcp_modbus.xlsx; do
    if [ ! -f "/xbrother/app/xtemplate/drivers/$f" ]; then
        log "FATAL: /xbrother/app/xtemplate/drivers/$f missing"
        exit 2
    fi
done

# Give sidecars a moment to come up.
log "waiting 3s for sidecars..."
sleep 3

# Start simctl-rtu in-container.
RTU_ENABLED="${E2E_RTU_ENABLED:-0}"
if [ "$RTU_ENABLED" = "1" ]; then
    if ! command -v socat >/dev/null 2>&1; then
        log "FATAL: socat missing but RTU requested"
        exit 2
    fi
    if ! command -v simctl >/dev/null 2>&1; then
        log "FATAL: simctl missing but RTU requested"
        exit 2
    fi

    # Remove any leftover symlinks from a prior run.
    rm -f /tmp/ptyA /tmp/ptyB

    log "launching socat PTY pair: /tmp/ptyA <-> /tmp/ptyB"
    socat -d -d \
        pty,raw,echo=0,link=/tmp/ptyA \
        pty,raw,echo=0,link=/tmp/ptyB \
        >/opt/app/log/socat.log 2>&1 &
    SOCAT_PID=$!

    # Wait for both symlinks to materialise (socat is async).
    for i in 1 2 3 4 5 6 7 8 9 10; do
        if [ -e /tmp/ptyA ] && [ -e /tmp/ptyB ]; then
            break
        fi
        sleep 0.5
    done
    if [ ! -e /tmp/ptyA ] || [ ! -e /tmp/ptyB ]; then
        log "FATAL: socat did not create PTY pair (see /opt/app/log/socat.log)"
        cat /opt/app/log/socat.log || true
        exit 3
    fi
    log "socat up (pid=$SOCAT_PID); ptyA=$(readlink -f /tmp/ptyA) ptyB=$(readlink -f /tmp/ptyB)"

    log "launching simctl-rtu on /tmp/ptyA"
    simctl modbus \
        --transport rtu \
        --serial /tmp/ptyA \
        --baud 9600 --parity N --data-bits 8 --stop-bits 1 \
        --slave-id 1 \
        --points /opt/app/e2e/sims/rtu.sim.json \
        --ctrl-addr ":9191" \
        --trace-out /opt/app/log/simctl-rtu.trace.jsonl \
        >/opt/app/log/simctl-rtu.log 2>&1 &
    SIMCTL_PID=$!
    sleep 1
    if ! kill -0 "$SIMCTL_PID" 2>/dev/null; then
        log "FATAL: simctl-rtu died immediately (see /opt/app/log/simctl-rtu.log)"
        cat /opt/app/log/simctl-rtu.log || true
        exit 4
    fi
    log "simctl-rtu up (pid=$SIMCTL_PID, control=:9191)"
fi

log "exec xboard.v2 -f /opt/app/config/xboard.json -e /opt/app/config/env.json"
exec /opt/app/bin/xboard.v2 \
    -f /opt/app/config/xboard.json \
    -e /opt/app/config/env.json
