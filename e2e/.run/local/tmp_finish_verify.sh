#!/bin/sh
# Continue from where tmp_run_clean_verify.sh was interrupted:
# the asserter trace was truncated and has ~20+ minutes of clean data.

set -xe

HOST_DIR=/tmp/e2e-mvp-report-v2
rm -rf "$HOST_DIR"
mkdir -p "$HOST_DIR"

echo "===== 1. Snapshot trace to host ====="
docker cp e2e-asserter:/work/xboard.jsonl "$HOST_DIR/xboard.jsonl"
wc -l "$HOST_DIR/xboard.jsonl"

echo "===== 2. Event-source histogram ====="
python3 - <<PY
import json, collections
counts = collections.Counter()
withv   = collections.Counter()
rid_v   = collections.Counter()
with open('$HOST_DIR/xboard.jsonl') as f:
    for line in f:
        line = line.strip()
        if not line: continue
        try: rec = json.loads(line)
        except Exception: continue
        s = rec.get('src','?')
        counts[s] += 1
        if rec.get('value') is not None:
            withv[s] += 1
            if rec.get('rid'):
                rid_v[(s, rec['rid'])] += 1
for s,n in counts.most_common():
    print(f"  {s:15} total={n:5}  with_value={withv.get(s,0):5}")
print()
for (s,rid),n in sorted(rid_v.items()):
    print(f"    {s:15} {rid:25} {n}")
PY

echo "===== 3. Synthesise intent.jsonl from sim doc ====="
# sim says raw regs 230/550 -> xboard engineering values 23/55 (0.1 factor).
# Intent set-value ts must predate xboard's first sample so lookupOracle resolves.
FIRST_XB_TS=$(head -n1 "$HOST_DIR/xboard.jsonl" | python3 -c 'import json,sys;print(json.loads(sys.stdin.read()).get("ts",0))')
CASE_START_TS=$(python3 -c "print($FIRST_XB_TS - 1.0)")
CASE_END_TS=$(tail -n1 "$HOST_DIR/xboard.jsonl" | python3 -c 'import json,sys;print(json.loads(sys.stdin.read()).get("ts",0)+1.0)')
cat > "$HOST_DIR/intent.jsonl" <<EOF
{"ts":$CASE_START_TS,"src":"intent","event":"case-start","extra":{"caseID":"modbus-tcp-smoke"}}
{"ts":$CASE_START_TS,"src":"intent","event":"set-value","rid":"e2e_tcp_1_1","value":23}
{"ts":$CASE_START_TS,"src":"intent","event":"set-value","rid":"e2e_tcp_1_2","value":55}
{"ts":$CASE_END_TS,"src":"intent","event":"case-end","extra":{"caseID":"modbus-tcp-smoke"}}
EOF
cat "$HOST_DIR/intent.jsonl"

echo "===== 4. Copy sim doc for --sim-doc ====="
docker exec e2e-simctl-tcp cat /etc/simctl/sims/tcp.sim.json > "$HOST_DIR/tcp.sim.json"
head -5 "$HOST_DIR/tcp.sim.json"

echo "===== 5. Run asserter verify ====="
docker run --rm \
  -v "$HOST_DIR:/work" \
  e2e-asserter:local \
  verify \
    --case=modbus-tcp-smoke \
    --xboard-trace=/work/xboard.jsonl \
    --intent=/work/intent.jsonl \
    --sim-doc=/work/tcp.sim.json \
    --reports-dir=/work \
    --mode=ci \
    --layers=L1,L2,L4,L5 \
    --north-push-interval-ms=60000 2>&1 | tee "$HOST_DIR/verify.stdout.log" || true
echo "verify finished"

echo "===== 6. Report artifacts ====="
ls -la "$HOST_DIR/modbus-tcp-smoke/"
echo "---- junit.xml ----"
cat "$HOST_DIR/modbus-tcp-smoke/junit.xml"
echo "---- summary.json key fields ----"
python3 - <<PY
import json
s = json.load(open('$HOST_DIR/modbus-tcp-smoke/summary.json'))
print('case     :', s.get('case'))
print('mode     :', s.get('mode'))
print('passed   :', s.get('passed'))
print('counters :', s.get('counters'))
print('bySeverity:', s.get('bySeverity'))
print('findings :')
for f in s.get('findings', [])[:20]:
    print(f"  [{f.get('Severity')}] {f.get('Layer')} rid={f.get('RID')} ch={f.get('Channel')}: {f.get('Message')}")
print('timeline.xboard (last 10 with_value events):')
kept = [e for e in s['timeline']['xboard'] if e.get('value') is not None]
for e in kept[-10:]:
    print(f"  {e.get('ts'):.3f} {e.get('src'):12} {e.get('rid'):25} value={e.get('value')} xbTsMs={e.get('xbTsMs')}")
print('timeline.sim count   :', len(s['timeline'].get('sim',[])))
print('timeline.intent count:', len(s['timeline'].get('intent',[])))
print('timeline.xboard count:', len(s['timeline'].get('xboard',[])))
PY

echo "===== 7. Package ====="
tar -czf /tmp/e2e-mvp-report-v2.tar.gz -C /tmp e2e-mvp-report-v2
ls -la /tmp/e2e-mvp-report-v2.tar.gz

exit 0
