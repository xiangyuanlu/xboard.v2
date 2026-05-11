#!/usr/bin/env bash
# Run every F-class case on the remote, print a short summary of each.
# Each case is ~85-100s; total ~7 min.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-f/*.sh tcp-mvp/tools/*.py

run_one() {
  local script=$1
  local case
  case=$(basename "$script" .sh)
  echo "================================================"
  echo "=== $case start"
  echo "================================================"
  bash "$script"
  rc=$?
  echo "rc=$rc"
  echo "--- asserter summary ---"
  python3 -c "
import json, sys, pathlib
p = pathlib.Path('/tmp/tcp-mvp/${case}/reports/${case}/summary.json')
if not p.exists():
    print('no summary'); sys.exit(0)
d = json.loads(p.read_text())
print(json.dumps({'passed': d.get('passed'), 'counters': d.get('counters'), 'bySeverity': d.get('bySeverity'), 'findings_first3': (d.get('findings') or [])[:3]}, indent=2, ensure_ascii=False))
"
  for suff in statusA statusB; do
    echo "--- status $suff ---"
    python3 -c "
import json, sys, pathlib
p = pathlib.Path('/tmp/tcp-mvp/${case}/reports/${case}-${suff}/summary.json')
if not p.exists():
    print('no $suff summary'); sys.exit(0)
d = json.loads(p.read_text())
ws = [{'label': w['label'], 'passed': w['passed'], 'op': w['op'], 'samples': w['samples'], 'failures_first3': (w.get('failures') or [])[:3]} for w in d.get('windows', [])]
print(json.dumps({'passed': d.get('passed'), 'windows': ws}, indent=2, ensure_ascii=False))
"
  done
  echo "RESULT: $case  rc=$rc"
  echo
  return $rc
}

# Start with F-05 (known good path) to fail fast on infra issues before
# committing 5 minutes to the rest.
declare -a order=(
  tcp-mvp/case-f/mvp-b-f05.sh
  tcp-mvp/case-f/mvp-b-f01.sh
  tcp-mvp/case-f/mvp-b-f03.sh
  tcp-mvp/case-f/mvp-b-f04.sh
)

declare -A rc_by_case
overall=0
for script in "${order[@]}"; do
  run_one "$script"
  this_rc=$?
  case_id=$(basename "$script" .sh)
  rc_by_case[$case_id]=$this_rc
  [[ $this_rc -ne 0 ]] && overall=$this_rc
done

echo "================================================"
echo "=== final summary"
echo "================================================"
for k in "${!rc_by_case[@]}"; do
  echo "$k = ${rc_by_case[$k]}"
done | sort
echo "overall=$overall"
