#!/usr/bin/env bash
# Push the new collect_ke.json into the running e2e-xboard container and
# restart xboard so the tightened publish.pushInterval (60s -> 2s) takes
# effect without rebuilding the image.
#
# We also verify the tighter cadence by watching nats traffic for 10s and
# counting frames.

set -uo pipefail

cd /root/e2e-run

echo "=== strip CRLF and copy collect_ke.json into xboard ==="
sed -i 's/\r$//' deploy/configs/collect_ke.json
docker cp deploy/configs/collect_ke.json e2e-xboard:/opt/app/config/collect_ke.json
docker exec e2e-xboard grep pushInterval /opt/app/config/collect_ke.json

echo
echo "=== restart xboard ==="
docker restart e2e-xboard >/dev/null
# xboard needs ~15s to finish boarding+first collect.
for i in $(seq 1 30); do
  if docker exec e2e-xboard wget -q -O- --timeout=2 "http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1" >/dev/null 2>&1; then
    echo "xboard healthy after ${i}s"
    break
  fi
  sleep 1
done

echo
echo "=== restart asserter (old fd may still point to rotated file) ==="
docker restart e2e-asserter >/dev/null
sleep 3
docker exec e2e-asserter ls -la /work/xboard.jsonl

echo
echo "=== count nats frames for 10s ==="
before=$(docker exec e2e-asserter wc -l </work/xboard.jsonl 2>/dev/null || echo 0)
echo "lines before=$before"
sleep 10
after=$(docker exec e2e-asserter wc -l </work/xboard.jsonl 2>/dev/null || echo 0)
echo "lines after=$after  (delta=$((after - before)))"

echo
echo "=== per-(src,rid) counts in the 10s window (just this window) ==="
python3 - <<'PY'
import json, collections, subprocess
raw = subprocess.check_output([
    "docker", "exec", "e2e-asserter", "tail", "-n", "500", "/work/xboard.jsonl"
])
c = collections.Counter()
for line in raw.splitlines():
    try:
        ev = json.loads(line)
    except ValueError:
        continue
    c[(ev.get("src","?"), ev.get("rid","?"))] += 1
for k, v in sorted(c.items()):
    print(f"{k[0]:<14} {k[1]:<14} n={v}")
PY
