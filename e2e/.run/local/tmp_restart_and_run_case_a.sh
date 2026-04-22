#!/usr/bin/env bash
# Reset asserter fd, sync latest tcp-mvp, rerun A-class cases.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-a/*.sh tcp-mvp/tools/*.py

echo "=== restart asserter (prior run clobbered fd via docker cp) ==="
docker restart e2e-asserter >/dev/null
for i in $(seq 1 15); do
  sz=$(docker exec e2e-asserter wc -c </work/xboard.jsonl 2>/dev/null || echo 0)
  if [[ "$sz" -gt 0 ]]; then
    echo "asserter writing after ${i}s (size=$sz)"
    break
  fi
  sleep 1
done
docker exec e2e-asserter sh -c 'pid=$(pidof asserter); ls -la /proc/$pid/fd/ | grep xboard.jsonl'

echo
echo "================================================"
echo "=== A-01 start"
echo "================================================"
bash tcp-mvp/case-a/mvp-a-01.sh; rc_01=$?
echo "rc_01=$rc_01"
echo "--- asserter summary ---"
cat /tmp/tcp-mvp/mvp-a-01/reports/mvp-a-01/summary.json 2>/dev/null | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(json.dumps({"passed": d.get("passed"), "counters": d.get("counters"), "bySeverity": d.get("bySeverity"), "findings": d.get("findings")[:5] if d.get("findings") else []}, indent=2, ensure_ascii=False))
' || echo "no asserter summary"
echo "--- status summary ---"
cat /tmp/tcp-mvp/mvp-a-01/reports/mvp-a-01-status/summary.json 2>/dev/null | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(json.dumps({"passed": d.get("passed"), "windows":[{**w, "failures":w.get("failures", [])[:3]} for w in d.get("windows",[])]}, indent=2, ensure_ascii=False))
' || echo "no status summary"

echo
echo "================================================"
echo "=== A-02 start"
echo "================================================"
bash tcp-mvp/case-a/mvp-a-02.sh; rc_02=$?
echo "rc_02=$rc_02"
echo "--- asserter ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02/summary.json 2>/dev/null | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(json.dumps({"passed": d.get("passed"), "counters": d.get("counters"), "bySeverity": d.get("bySeverity"), "findings": d.get("findings")[:5] if d.get("findings") else []}, indent=2, ensure_ascii=False))
' || echo "no asserter summary"
echo "--- status A ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02-statusA/summary.json 2>/dev/null | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(json.dumps({"passed": d.get("passed"), "windows":[{**w, "failures":w.get("failures", [])[:3]} for w in d.get("windows",[])]}, indent=2, ensure_ascii=False))
' || echo "no status A summary"
echo "--- status B ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02-statusB/summary.json 2>/dev/null | python3 -c '
import json, sys
d = json.load(sys.stdin)
print(json.dumps({"passed": d.get("passed"), "windows":[{**w, "failures":w.get("failures", [])[:3]} for w in d.get("windows",[])]}, indent=2, ensure_ascii=False))
' || echo "no status B summary"

echo
echo "=== final rc_01=$rc_01  rc_02=$rc_02 ==="
