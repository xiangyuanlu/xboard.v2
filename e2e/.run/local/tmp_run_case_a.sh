#!/usr/bin/env bash
# Drive the two A-class cases on the remote host. Each case is
# independent so they're run back-to-back, and each one has its own
# archive under /root/e2e-run/artifacts/tcp-mvp/<case-id>/.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-a/*.sh
chmod +x tcp-mvp/tools/*.py

echo "================================================"
echo "=== A-01 start"
echo "================================================"
bash tcp-mvp/case-a/mvp-a-01.sh
rc_01=$?
echo "rc_01=$rc_01"
echo
ls -la /tmp/tcp-mvp/mvp-a-01/ || true
echo "--- summary.json ---"
cat /tmp/tcp-mvp/mvp-a-01/reports/mvp-a-01/summary.json 2>/dev/null | head -c 1500 || echo "NO asserter summary"
echo
echo "--- status summary ---"
cat /tmp/tcp-mvp/mvp-a-01/reports/mvp-a-01-status/summary.json 2>/dev/null | head -c 1500 || echo "NO status summary"

echo
echo "================================================"
echo "=== A-02 start"
echo "================================================"
bash tcp-mvp/case-a/mvp-a-02.sh
rc_02=$?
echo "rc_02=$rc_02"
echo
ls -la /tmp/tcp-mvp/mvp-a-02/ || true
echo "--- asserter summary ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02/summary.json 2>/dev/null | head -c 1500 || echo "NO asserter summary"
echo
echo "--- status A (fault board) ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02-statusA/summary.json 2>/dev/null | head -c 1500 || echo "NO status A summary"
echo
echo "--- status B (isolation board) ---"
cat /tmp/tcp-mvp/mvp-a-02/reports/mvp-a-02-statusB/summary.json 2>/dev/null | head -c 1500 || echo "NO status B summary"

echo
echo "================================================"
echo "=== final rc"
echo "================================================"
echo "A-01=$rc_01  A-02=$rc_02"
