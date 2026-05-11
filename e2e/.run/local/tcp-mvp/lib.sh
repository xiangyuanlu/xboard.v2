#!/usr/bin/env bash
# tcp-mvp/lib.sh — shared helpers for every Modbus TCP MVP case script.
#
# This file is always `source`d, never executed directly. It runs on the
# env-dev host (192.168.3.175) inside the e2e-xboard-smoke compose project,
# and expects:
#
#   - e2e-xboard, e2e-asserter, e2e-simctl-tcp, e2e-simctl-tcp-2, e2e-nats
#     and e2e-netjuggler containers UP (compose stack already bootstrapped)
#   - `python3` on the host
#   - Fault injection uses e2e-netjuggler (shares xboard's netns) so
#     `iptables -A OUTPUT -d <simctl-ip>` partitions xboard without
#     touching xboard's own image.
#
# Intent model (kept tiny on purpose):
#   - case_init writes case-start @ t=0
#   - fault_* wrappers write fault-on / fault-off with relative TS
#   - expect_* wrappers write set-value / expect for L1 oracle
#   - case_end writes case-end and snapshots the trace
#
# Report contract:
#   - run_verify → JUnit + summary.json under $CASE_DIR/reports/<case>/
#   - run_status_verdict → JUnit under $CASE_DIR/reports/<case>-status/
#   - archive_case ships everything into
#     /root/e2e-run/artifacts/tcp-mvp/<case-id>/
#
# Usage:
#   source /root/e2e-run/tcp-mvp/lib.sh
#   case_init mvp-b-f05
#   expect_steady_value e2e_tcp_1_1 23
#   fault_net_drop e2e_tcp_1
#   sleep 30
#   fault_net_revert e2e_tcp_1
#   sleep 30
#   case_end
#   run_verify http-collect,nats
#   run_status_verdict "baseline=0:20 ==1|fault=22:50 !=1|recovery=55:120 ==1"
#   archive_case

set -uo pipefail   # no -e here; case scripts must be free to continue on
                   # individual command failure (fault-injection noise).

# --- config ------------------------------------------------------------------

: "${TCPMVP_LIB_DIR:=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
: "${TCPMVP_TOOLS_DIR:=$TCPMVP_LIB_DIR/tools}"
: "${TCPMVP_WORK_ROOT:=/tmp/tcp-mvp}"
: "${TCPMVP_ARTIFACTS_ROOT:=/root/e2e-run/artifacts/tcp-mvp}"
: "${TCPMVP_COMPOSE_PROJECT:=e2e-xboard-smoke}"

# Board id → simctl IP + container mapping. Keep these as a single source
# of truth — resources.json on xboard's side must stay in sync with them.
declare -A TCPMVP_BOARD_IP=(
  [e2e_tcp_1]=172.31.77.10
  [e2e_tcp_2]=172.31.77.11
)
declare -A TCPMVP_BOARD_CTN=(
  [e2e_tcp_1]=e2e-simctl-tcp
  [e2e_tcp_2]=e2e-simctl-tcp-2
)
declare -A TCPMVP_BOARD_CTRL=(
  [e2e_tcp_1]=9090
  [e2e_tcp_2]=9090
)

# --- state (per case) --------------------------------------------------------

CASE_ID=""
CASE_DIR=""
CASE_INTENT=""
CASE_TRACE=""
CASE_REPORTS=""
CASE_START_EPOCH=0
CASE_EXIT=0  # running max: non-zero if any layer reports a blocking finding

# --- logging -----------------------------------------------------------------

_log() { printf '[lib] %s\n' "$*" >&2; }
_die() { _log "FATAL: $*"; exit 2; }

# --- util --------------------------------------------------------------------

# Wall-clock timestamp for intent.jsonl in unix epoch seconds. MUST match
# the basis used by the asserter's Writer.Emit, which fills zero-TS events
# with `time.Now().UnixNano()/1e9`. If we emitted relative seconds instead,
# every xboard sample (TS ≈ 1.77e9) would fall outside intent's 0..N
# window and L1's AnySteadyWindowContains would silently reject
# everything.
_now_epoch() {
  date +%s.%3N 2>/dev/null || date +%s
}

# Convenience: seconds since case_init. For humans reading logs only;
# never used as a timestamp on the wire.
_rel_now() {
  if [[ $CASE_START_EPOCH -eq 0 ]]; then
    echo 0
  else
    echo $(( $(date +%s) - CASE_START_EPOCH ))
  fi
}

# Emit a single intent event. Writes valid JSON Lines to $CASE_INTENT.
# First arg: event name. Remaining args: kv string pairs, separately
# packaged so quoting is deterministic. No bash-escapes; we stick to
# alphanumeric + dot + dash in values.
#
# Accepted kv keys (anything else is placed inside an `"extra"` object):
#   rid      → top-level "rid"
#   value    → top-level "value" (treated as JSON number if it parses,
#              else a JSON string)
#   channel  → top-level "channel"
_emit_intent() {
  [[ -z $CASE_INTENT ]] && _die "_emit_intent called before case_init"
  local event=$1 ; shift
  local ts
  ts=$(_now_epoch)
  python3 - "$CASE_INTENT" "$ts" "$event" "$@" <<'PY'
import json, sys
intent_path, ts, event, *kvs = sys.argv[1:]
ev = {"ts": float(ts), "src": "intent", "event": event}
extra = {}
for raw in kvs:
    if "=" not in raw:
        extra[raw] = True
        continue
    k, _, v = raw.partition("=")
    if k == "rid":
        ev["rid"] = v
    elif k == "channel":
        ev["channel"] = v
    elif k == "value":
        try:
            ev["value"] = float(v) if "." in v else int(v)
        except ValueError:
            ev["value"] = v
    else:
        extra[k] = v
if extra:
    ev["extra"] = extra
with open(intent_path, "a", encoding="utf-8") as fh:
    fh.write(json.dumps(ev, ensure_ascii=False) + "\n")
PY
}

# --- case lifecycle ----------------------------------------------------------

case_init() {
  CASE_ID=$1
  CASE_DIR=$TCPMVP_WORK_ROOT/$CASE_ID
  CASE_INTENT=$CASE_DIR/intent.jsonl
  CASE_TRACE=$CASE_DIR/xboard.jsonl
  CASE_REPORTS=$CASE_DIR/reports
  CASE_EXIT=0

  rm -rf "$CASE_DIR"
  mkdir -p "$CASE_REPORTS"
  : > "$CASE_INTENT"

  # Record wall-clock start; case_end will slice the live xboard.jsonl on
  # the way out so each case gets just its own window even though the
  # asserter keeps appending for the whole stack lifetime.
  #
  # Do NOT truncate /work/xboard.jsonl: docker exec + busybox sh redirect
  # performs unlink+create, which leaves the asserter's fd dangling on a
  # deleted inode. The slicing approach below sidesteps that entirely.
  CASE_START_EPOCH=$(date +%s)
  _emit_intent case-start case_id="$CASE_ID"
  _log "case_init $CASE_ID  (dir=$CASE_DIR, start_epoch=$CASE_START_EPOCH)"
}

case_end() {
  _emit_intent case-end
  # Give asserter collectors a beat to flush in-flight samples.
  sleep 2
  local raw=$CASE_DIR/xboard.full.jsonl
  docker cp e2e-asserter:/work/xboard.jsonl "$raw" || _die "cannot snapshot trace"
  # Slice: keep only events at or after case start so verify windows align
  # with the per-case intent.jsonl.
  python3 - "$raw" "$CASE_TRACE" "$CASE_START_EPOCH" <<'PY'
import json, sys
src, dst, epoch = sys.argv[1:]
epoch = float(epoch)
kept = 0
with open(src, "rb") as fin, open(dst, "w", encoding="utf-8") as fout:
    for raw in fin:
        line = raw.decode("utf-8", "replace").rstrip()
        if not line:
            continue
        try:
            ev = json.loads(line)
        except ValueError:
            continue
        if float(ev.get("ts", 0.0)) >= epoch:
            fout.write(line + "\n")
            kept += 1
print(kept)
PY
  rm -f "$raw"
  local lines
  lines=$(wc -l < "$CASE_TRACE" 2>/dev/null || echo 0)
  _log "case_end $CASE_ID  (trace_lines=$lines)"
}

# --- expectations (intent-layer) --------------------------------------------

# Declare that RID should settle at VALUE in steady-state. Drives L1 oracle.
# Multiple calls per case are fine; duplicates are idempotent.
expect_steady_value() {
  local rid=$1 value=$2
  _emit_intent expect rid="$rid" value="$value"
}

# --- fault injection: network layer (netjuggler / tc) -----------------------

# Make sure e2e-netjuggler actually shares e2e-xboard's netns. Compose stores
# `network_mode: service:e2e-xboard` as a container-id pointer at attach
# time. If xboard has been recreated since, netjuggler's pointer is stale
# and falls back to its own empty netns (lo only, no eth0). iptables rules
# then apply to a netns that carries zero xboard traffic, so fault injection
# silently no-ops. We detect the drift and rebind transparently.
ensure_netjuggler_bound() {
  local xid mode
  xid=$(docker inspect -f '{{.Id}}' e2e-xboard 2>/dev/null) || _die "e2e-xboard not running"
  mode=$(docker inspect -f '{{.HostConfig.NetworkMode}}' e2e-netjuggler 2>/dev/null || true)
  if [[ $mode == "container:$xid" ]]; then
    # Even if the pointer matches, an earlier race can leave the netns
    # unpopulated; do a cheap interface sanity check.
    if docker exec e2e-netjuggler ip -br addr 2>/dev/null | grep -q '^eth0'; then
      return 0
    fi
  fi
  _log "netjuggler netns drifted (mode=$mode, xboard=$xid); rebinding"
  docker rm -f e2e-netjuggler >/dev/null 2>&1 || true
  docker run -d \
    --name e2e-netjuggler \
    --network="container:$xid" \
    --cap-add=NET_ADMIN --cap-add=NET_RAW \
    --restart unless-stopped \
    --entrypoint /sbin/tini \
    e2e-netjuggler:local -- sleep infinity >/dev/null
  # Give it a moment to populate.
  sleep 1
  docker exec e2e-netjuggler ip -br addr 2>/dev/null | grep -q '^eth0' \
    || _die "netjuggler still without eth0 after rebind; inspect docker"
}

# Partition xboard → simctl-BOARD traffic at the TCP layer. Idempotent
# append/delete so repeated calls are safe to script.
fault_net_drop() {
  local board=$1
  local ip=${TCPMVP_BOARD_IP[$board]:-}
  [[ -z $ip ]] && _die "unknown board $board for net-drop"
  ensure_netjuggler_bound
  docker exec e2e-netjuggler iptables -C OUTPUT -d "$ip" -p tcp --dport 5020 -j DROP 2>/dev/null \
    || docker exec e2e-netjuggler iptables -A OUTPUT -d "$ip" -p tcp --dport 5020 -j DROP
  _emit_intent fault-on type=net-drop rid="$board" ip="$ip"
  _log "fault_net_drop $board ($ip)"
}

fault_net_revert() {
  local board=$1
  local ip=${TCPMVP_BOARD_IP[$board]:-}
  [[ -z $ip ]] && _die "unknown board $board for net-revert"
  ensure_netjuggler_bound
  docker exec e2e-netjuggler iptables -D OUTPUT -d "$ip" -p tcp --dport 5020 -j DROP 2>/dev/null || true
  _emit_intent fault-off type=net-drop rid="$board" ip="$ip"
  _log "fault_net_revert $board ($ip)"
}

# Generic tc-netem wrapper for jitter cases. SPEC is passed verbatim to
# `tc qdisc add dev eth0 root netem <spec>`. Example specs:
#   "loss 30%"                         # 30% random drop
#   "delay 500ms 200ms distribution normal"
#   "loss 15% delay 200ms"             # combined
fault_netem() {
  local spec="$*"
  ensure_netjuggler_bound
  # Clean any leftover first — rerun-safety.
  docker exec e2e-netjuggler tc qdisc del dev eth0 root 2>/dev/null || true
  docker exec e2e-netjuggler sh -c "tc qdisc add dev eth0 root netem $spec" \
    || _die "tc qdisc add failed: $spec"
  _emit_intent fault-on type=netem spec="$spec"
  _log "fault_netem [$spec]"
}

fault_netem_revert() {
  ensure_netjuggler_bound
  docker exec e2e-netjuggler tc qdisc del dev eth0 root 2>/dev/null || true
  _emit_intent fault-off type=netem
  _log "fault_netem_revert"
}

# --- fault injection: container layer (docker stop / pause / kill) ----------

fault_container_stop() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  [[ -z $ctn ]] && _die "unknown board $board for container-stop"
  docker stop "$ctn" >/dev/null
  _emit_intent fault-on type=container-stop rid="$board" container="$ctn"
  _log "fault_container_stop $board ($ctn)"
}

fault_container_start() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  [[ -z $ctn ]] && _die "unknown board $board for container-start"
  docker start "$ctn" >/dev/null
  _emit_intent fault-off type=container-stop rid="$board" container="$ctn"
  _log "fault_container_start $board ($ctn)"
}

fault_container_kill9() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  [[ -z $ctn ]] && _die "unknown board $board for container-kill9"
  # `docker kill -s KILL` would trigger the compose `restart: unless-stopped`
  # policy and Docker would silently bring simctl back in ~1s — xboard
  # would barely notice. `docker stop -t 0` flags the exit as user-driven
  # so the restart policy is bypassed, and the -t 0 grace period makes
  # the TCP disconnect essentially instant (SIGKILL after 0s SIGTERM).
  # Semantic: "violent crash that stays down until we say start".
  docker stop -t 0 "$ctn" >/dev/null
  _emit_intent fault-on type=container-kill9 rid="$board" container="$ctn"
  _log "fault_container_kill9 $board ($ctn)"
}

fault_container_pause() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  [[ -z $ctn ]] && _die "unknown board $board for container-pause"
  docker pause "$ctn" >/dev/null
  _emit_intent fault-on type=container-pause rid="$board" container="$ctn"
  _log "fault_container_pause $board ($ctn)"
}

fault_container_unpause() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  [[ -z $ctn ]] && _die "unknown board $board for container-unpause"
  docker unpause "$ctn" >/dev/null
  _emit_intent fault-off type=container-pause rid="$board" container="$ctn"
  _log "fault_container_unpause $board ($ctn)"
}

# --- fault injection: simctl control plane ----------------------------------

# Inject a fault spec on the simctl HTTP control plane inside a board's
# simulator container. SPEC is a JSON fragment matching
# `e2e/simulators/internal/fault/profile.go:Spec` — e.g.:
#   '{"error_rate":10000,"scope":"all"}'           # 100% error frames
#   '{"delay_ms":500,"jitter_ms":200,"scope":"all"}'
#   '{"malform_rate":10000,"scope":"all"}'         # malformed ADU
fault_simctl_inject() {
  local board=$1 ; shift
  local spec=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  local port=${TCPMVP_BOARD_CTRL[$board]:-9090}
  [[ -z $ctn ]] && _die "unknown board $board for simctl-inject"
  # wget in the alpine image accepts --post-data; fall back to wget -O- if
  # busybox flavour differs.
  docker exec -i "$ctn" sh -c "wget -qO- --header='Content-Type: application/json' \
    --post-data='$spec' 'http://127.0.0.1:$port/v1/inject'" >/dev/null \
    || _die "simctl inject failed on $ctn"
  _emit_intent fault-on type=simctl-inject rid="$board" container="$ctn" spec="$spec"
  _log "fault_simctl_inject $board [$spec]"
}

fault_simctl_revert() {
  local board=$1
  local ctn=${TCPMVP_BOARD_CTN[$board]:-}
  local port=${TCPMVP_BOARD_CTRL[$board]:-9090}
  [[ -z $ctn ]] && _die "unknown board $board for simctl-revert"
  docker exec -i "$ctn" sh -c "wget -qO- --post-data='{}' \
    'http://127.0.0.1:$port/v1/inject/revert'" >/dev/null 2>&1 || true
  _emit_intent fault-off type=simctl-inject rid="$board" container="$ctn"
  _log "fault_simctl_revert $board"
}

# --- verdict -----------------------------------------------------------------

# Run the asserter over the snapshot trace. REQUIRE_CHANS is a
# comma-separated whitelist (e.g. "http-collect,nats").
#
# IMPORTANT: we MUST NOT touch /work/xboard.jsonl — that's the asserter
# writer's live file, and `docker cp` overwrites by unlink+create,
# which instantly orphans the writer's fd (pos keeps advancing against
# a deleted inode, new file stays 0 bytes). Instead, stage each case's
# snapshot under a per-case dir inside the container and point
# `verify --xboard-trace` at that path.
run_verify() {
  local require="${1:-http-collect,nats}"
  [[ -z $CASE_ID ]] && _die "run_verify before case_init"

  local stage="/work/cases/$CASE_ID"
  docker exec e2e-asserter mkdir -p "$stage"
  docker cp "$CASE_INTENT" "e2e-asserter:$stage/intent.jsonl"
  docker cp "$CASE_TRACE"  "e2e-asserter:$stage/xboard.jsonl"

  _log "run_verify --require-channels=$require  (stage=$stage)"
  docker exec e2e-asserter /usr/local/bin/asserter verify \
    --case "$CASE_ID" \
    --xboard-trace "$stage/xboard.jsonl" \
    --intent "$stage/intent.jsonl" \
    --reports-dir "$stage/reports" \
    --require-channels "$require" \
    || CASE_EXIT=$?

  rm -rf "$CASE_REPORTS/$CASE_ID"
  docker cp "e2e-asserter:$stage/reports/$CASE_ID" "$CASE_REPORTS/" 2>/dev/null || true
}

# Run the Python status-window verdict. SPEC format:
#   "label1=tA:tB ==1 | label2=tA:tB !=1 | ..."
#   (spaces are tolerated around `|` but not inside the window.)
# The checker writes its own JUnit under
# $CASE_REPORTS/$CASE_ID-status/junit.xml.
#
# Extra args (after SPEC) are forwarded to status_verdict.py so callers
# can restrict by --rids, --channels, etc. without re-wrapping the tool:
#   run_status_verdict "steady=0:30 ==1" --rids e2e_tcp_2_1,e2e_tcp_2_2
run_status_verdict() {
  local spec="$1" ; shift || true
  [[ -z $CASE_ID ]] && _die "run_status_verdict before case_init"
  _log "run_status_verdict [$spec] $*"
  python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
    --trace "$CASE_TRACE" \
    --intent "$CASE_INTENT" \
    --case "$CASE_ID" \
    --out-dir "$CASE_REPORTS/${CASE_ID}-status" \
    --spec "$spec" \
    "$@" || CASE_EXIT=$?
}

# --- archival ----------------------------------------------------------------

archive_case() {
  local dst=$TCPMVP_ARTIFACTS_ROOT/$CASE_ID
  rm -rf "$dst"
  mkdir -p "$dst"
  cp -a "$CASE_INTENT" "$CASE_TRACE" "$dst/" 2>/dev/null || true
  cp -a "$CASE_REPORTS/." "$dst/" 2>/dev/null || true
  _log "archive_case → $dst  (exit=$CASE_EXIT)"
}

# Convenience for case scripts to exit with the accumulated pass/fail.
case_exit() {
  [[ $CASE_EXIT -eq 0 ]] && _log "CASE OK   $CASE_ID" || _log "CASE FAIL $CASE_ID  exit=$CASE_EXIT"
  exit "$CASE_EXIT"
}
