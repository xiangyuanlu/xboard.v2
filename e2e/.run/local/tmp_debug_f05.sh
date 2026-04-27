#!/usr/bin/env bash
# Inspect F05's trace to understand why status didn't flip.
set -uo pipefail

TRACE=/tmp/tcp-mvp/mvp-b-f05/xboard.jsonl
INTENT=/tmp/tcp-mvp/mvp-b-f05/intent.jsonl
[[ -s $TRACE ]] || { echo "no trace"; exit 1; }

echo "=== intent timeline (fault-on/off) ==="
grep -E 'case-start|fault-on|fault-off|case-end' "$INTENT"

echo
echo "=== status distribution per 5s bucket, per (src, rid) ==="
python3 - "$TRACE" "$INTENT" <<'PY'
import json, sys, collections
trace, intent = sys.argv[1], sys.argv[2]
cs = None
for line in open(intent):
    ev = json.loads(line)
    if ev.get("event") == "case-start":
        cs = float(ev["ts"])
        break
print(f"case_start={cs}")

# bucket events in 5s relative windows
rows = collections.defaultdict(lambda: collections.Counter())
for line in open(trace):
    try:
        ev = json.loads(line)
    except ValueError:
        continue
    ts = ev.get("ts")
    if ts is None or ev.get("rid") not in ("e2e_tcp_1_1", "e2e_tcp_1_2", "e2e_tcp_2_1", "e2e_tcp_2_2"):
        continue
    rel = int(float(ts) - cs)
    bucket = (rel // 5) * 5
    key = (bucket, ev.get("src"), ev.get("rid"))
    rows[key][ev.get("status")] += 1

# pretty print
for key in sorted(rows):
    bucket, src, rid = key
    counts = dict(rows[key])
    print(f"t={bucket:>3}s  {src:<14} {rid:<14}  {counts}")
PY

echo
echo "=== netjuggler iptables state right NOW (was rule persisted past case?) ==="
docker exec e2e-netjuggler iptables -S OUTPUT

echo
echo "=== xboard log tail (last 40 lines) ==="
docker exec e2e-xboard sh -c 'tail -n 40 /opt/app/log/*.log 2>/dev/null || tail -n 40 /var/log/*.log 2>/dev/null' || true
