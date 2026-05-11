#!/bin/sh
# Run a clean asserter window: reset trace, wait for >=3 NATS push cycles,
# synthesise an intent.jsonl oracle from the sim doc, then invoke
# `asserter verify` with L1/L2/L4/L5 and real --north-push-interval-ms.

set -xe

HOST_DIR=/tmp/e2e-mvp-report-v2
rm -rf "$HOST_DIR"
mkdir -p "$HOST_DIR"

echo "===== 1. Reset xboard.jsonl inside asserter container ====="
docker exec e2e-asserter sh -c ': > /work/xboard.jsonl'

echo "===== 2. Wait 300s for clean collection (>=5 NATS pushes @60s + cold-boot buffer) ====="
START_TS=$(date +%s)
sleep 300
END_TS=$(date +%s)
echo "window: $START_TS .. $END_TS (duration $((END_TS - START_TS))s)"

echo "===== 3. Snapshot trace to host ====="
docker cp e2e-asserter:/work/xboard.jsonl "$HOST_DIR/xboard.jsonl"
wc -l "$HOST_DIR/xboard.jsonl"

echo "===== 4. Event-source histogram (quick sanity) ====="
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

echo "===== 5. Synthesise intent.jsonl from sim doc ====="
# simctl's sim.json says raw regs 230/550 -> xboard presents them as engineering
# values 23 / 55 (the point-table divides by 10). The oracle is therefore 23/55.
# case-start ts must predate first xboard sample so lookupOracle succeeds.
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

echo "===== 6. Also copy sim doc for --sim-doc (scan interval metadata) ====="
docker exec e2e-simctl-tcp cat /etc/simctl/sims/tcp.sim.json > "$HOST_DIR/tcp.sim.json"
head -5 "$HOST_DIR/tcp.sim.json"

echo "===== 7. Run asserter verify ====="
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
    --north-push-interval-ms=60000 2>&1 | tee "$HOST_DIR/verify.stdout.log"
VERIFY_RC=${PIPESTATUS[0]}
echo "verify exit code: $VERIFY_RC"

echo "===== 8. Report directory ====="
ls -la "$HOST_DIR/modbus-tcp-smoke/"
echo "---- junit.xml ----"
cat "$HOST_DIR/modbus-tcp-smoke/junit.xml"
echo "---- summary.json (first 200 lines) ----"
head -n 200 "$HOST_DIR/modbus-tcp-smoke/summary.json"

echo "===== 9. Package for SCP pickup ====="
tar -czf /tmp/e2e-mvp-report-v2.tar.gz -C /tmp e2e-mvp-report-v2
ls -la /tmp/e2e-mvp-report-v2.tar.gz

exit 0
