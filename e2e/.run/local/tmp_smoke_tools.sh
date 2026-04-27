#!/usr/bin/env bash
# Sanity-check the three python tools against the real smoke artifacts.
# Does NOT restart any container; purely post-hoc analysis.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/tools/*.py

CASE_DIR=/tmp/tcp-mvp/tcp-mvp-smoke
TRACE=$CASE_DIR/xboard.jsonl
INTENT=$CASE_DIR/intent.jsonl

[[ -s $TRACE ]]  || { echo "no trace"; exit 1; }
[[ -s $INTENT ]] || { echo "no intent"; exit 1; }

echo "================================================"
echo "=== 1) status_verdict e2e_tcp_1 (dropped board) "
echo "================================================"
python3 tcp-mvp/tools/status_verdict.py \
  --case tcp-mvp-smoke-statusA \
  --trace "$TRACE" --intent "$INTENT" \
  --out-dir "$CASE_DIR/reports/tcp-mvp-smoke-statusA" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "baseline=0:18 ==1 | fault=25:43 !=1 | recovery=55:70 ==1"
rc_a=$?
echo "exit_A=$rc_a"
echo
echo "--- summary.json ---"
cat "$CASE_DIR/reports/tcp-mvp-smoke-statusA/summary.json"
echo

echo "================================================"
echo "=== 2) status_verdict e2e_tcp_2 (healthy board)"
echo "================================================"
python3 tcp-mvp/tools/status_verdict.py \
  --case tcp-mvp-smoke-statusB \
  --trace "$TRACE" --intent "$INTENT" \
  --out-dir "$CASE_DIR/reports/tcp-mvp-smoke-statusB" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:70 ==1"
rc_b=$?
echo "exit_B=$rc_b"
cat "$CASE_DIR/reports/tcp-mvp-smoke-statusB/summary.json"
echo

echo "================================================"
echo "=== 3) synth_intent (flag-driven)             ="
echo "================================================"
python3 tcp-mvp/tools/synth_intent.py \
  --case synth-demo \
  --anchor 1700000000 \
  --out /tmp/tcp-mvp/synth-demo/intent.jsonl \
  --expect e2e_tcp_1_1=23 \
  --expect e2e_tcp_1_2=55 \
  --event 'case-start@0' \
  --event 'fault-on@30 rid=e2e_tcp_1 type=container-stop' \
  --event 'fault-off@45 rid=e2e_tcp_1 type=container-stop' \
  --event 'case-end@90'
cat /tmp/tcp-mvp/synth-demo/intent.jsonl

echo
echo "================================================"
echo "=== 4) synth_intent (spec-driven)             ="
echo "================================================"
cat > /tmp/tcp-mvp/synth-demo/case.json <<'JSON'
{
  "case": "synth-demo-2",
  "anchor": 1700000000,
  "expects": [
    {"rid": "e2e_tcp_2_1", "value": 90},
    {"rid": "e2e_tcp_2_2", "value": 120}
  ],
  "events": [
    {"t": 0,  "event": "case-start"},
    {"t": 30, "event": "fault-on",  "rid": "e2e_tcp_2", "extra": {"type": "net-drop", "ip": "172.31.77.11"}},
    {"t": 60, "event": "fault-off", "rid": "e2e_tcp_2", "extra": {"type": "net-drop"}},
    {"t": 120,"event": "case-end"}
  ]
}
JSON
python3 tcp-mvp/tools/synth_intent.py \
  --spec /tmp/tcp-mvp/synth-demo/case.json \
  --out  /tmp/tcp-mvp/synth-demo/intent-2.jsonl
cat /tmp/tcp-mvp/synth-demo/intent-2.jsonl

echo
echo "================================================"
echo "=== 5) merge_junit (aggregate smoke reports)  ="
echo "================================================"
python3 tcp-mvp/tools/merge_junit.py \
  --in-dir "$CASE_DIR/reports" \
  --out    "$CASE_DIR/reports/junit-roll-up.xml"
echo
echo "--- roll-up head ---"
head -n 20 "$CASE_DIR/reports/junit-roll-up.xml"

echo
echo "DONE rc_a=$rc_a rc_b=$rc_b"
