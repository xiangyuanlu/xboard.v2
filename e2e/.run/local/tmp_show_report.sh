#!/usr/bin/env bash
# Summarise the latest tcp-mvp report battery.
set -uo pipefail

ROOT=/root/e2e-run/artifacts/tcp-mvp

echo "=================================================================="
echo "  Aggregate JUnit: $ROOT/junit-aggregate.xml"
echo "=================================================================="
python3 - "$ROOT/junit-aggregate.xml" <<'PY'
import sys, xml.etree.ElementTree as ET
tree = ET.parse(sys.argv[1]); root = tree.getroot()
tot = int(root.get("tests",0)); fail = int(root.get("failures",0)); err = int(root.get("errors",0))
print(f"testsuites: name={root.get('name')} tests={tot} failures={fail} errors={err}")
print()
print(f"{'suite':<70} {'tests':>6} {'fail':>5}")
print("-"*85)
for s in root.findall("testsuite"):
    print(f"{s.get('name','?'):<70} {s.get('tests','0'):>6} {s.get('failures','0'):>5}")
print()
bad = []
for s in root.findall("testsuite"):
    for tc in s.findall("testcase"):
        for f in tc.findall("failure"):
            bad.append((s.get("name"), tc.get("name"), f.get("message")))
if bad:
    print("FAILING TESTCASES:")
    for (s,t,m) in bad: print(f"  {s} :: {t} -- {m}")
else:
    print("All testcases passed.")
PY

echo
echo "=================================================================="
echo "  Per-case key metrics"
echo "=================================================================="
for d in $(ls -1 "$ROOT" | grep -E '^mvp-' | sort); do
  case_dir="$ROOT/$d"
  echo
  echo "---- $d ----"
  # status_verdict summary (if any)
  for sub in "$case_dir"/*-status*  "$case_dir"/*-isolation "$case_dir"/*-fault-sanity "$case_dir"/*-timing; do
    [[ -d "$sub" ]] || continue
    if [[ -f "$sub/summary.json" ]]; then
      echo "  [$(basename $sub)] summary.json highlights:"
      python3 - "$sub/summary.json" <<'PY'
import json, sys, pathlib
p = sys.argv[1]
d = json.loads(open(p).read())
if "windows" in d:
    for w in d["windows"]:
        tag = "OK" if w.get("passed") else "FAIL"
        print(f"    {tag:4s} {w['label']:<10} {w['op']:<14} samples={w['samples']:<4} fail={w['failure_count']}")
elif "fault_detect_s" in d:
    fd = d["fault_detect_s"]; rv = d["recovery_s"]
    fd_s = f"{fd:.2f}s" if fd is not None else "n/a"
    rv_s = f"{rv:.2f}s" if rv is not None else "n/a"
    print(f"    fault_detect={fd_s} (sla<={d['sla_fault']}s, {'OK' if d['fault_ok'] else 'FAIL'})")
    print(f"    recovery    ={rv_s} (sla<={d['sla_recovery']}s, {'OK' if d['recovery_ok'] else 'FAIL'})")
PY
    fi
  done
  # asserter summary.json (L1 findings)
  if [[ -f "$case_dir/$d/summary.json" ]]; then
    python3 - "$case_dir/$d/summary.json" <<'PY'
import json, sys
d = json.loads(open(sys.argv[1]).read())
n = d.get("findings_count", len(d.get("findings",[])))
print(f"  [asserter-L1] findings={n}  case={d.get('case','?')}")
PY
  fi
done
