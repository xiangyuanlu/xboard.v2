#!/usr/bin/env bash
# Inspect what the asserter captured for each (channel, rid) pair in the
# most recent smoke run.
set -uo pipefail

cd /root/e2e-run

TRACE=/tmp/tcp-mvp/tcp-mvp-smoke/xboard.jsonl
[[ -s $TRACE ]] || { echo "no trace at $TRACE"; exit 1; }

echo "=== event count per (src, rid) ==="
python3 - "$TRACE" <<'PY'
import json, collections, sys
counts = collections.Counter()
vals = collections.defaultdict(set)
for line in open(sys.argv[1]):
    line = line.strip()
    if not line:
        continue
    try:
        ev = json.loads(line)
    except ValueError:
        continue
    key = (ev.get("src", "?"), ev.get("rid", "?"))
    counts[key] += 1
    if "value" in ev and ev["value"] is not None:
        vals[key].add(str(ev["value"])[:40])
for k in sorted(counts):
    samples = sorted(vals[k])[:6]
    print(f"{k[0]:<14} {k[1]:<14} n={counts[k]:<4} values={samples}")
PY

echo
echo "=== nats topics in trace (channel/subject hints) ==="
grep -Eo '"topic":"[^"]+"' "$TRACE" | sort -u | head -20 || true

echo
echo "=== asserter process cmdline (to confirm --nats-subject etc.) ==="
docker exec e2e-asserter sh -c 'cat /proc/1/cmdline | tr \\0 " " ; echo'
docker exec e2e-asserter sh -c 'for f in /proc/[0-9]*/cmdline; do cat $f | tr \\0 " "; echo; done' | grep -i asserter || true
