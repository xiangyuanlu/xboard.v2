#!/usr/bin/env bash
# Smoke-run all three J cases back-to-back on the env-dev stack.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-j/*.sh tcp-mvp/tools/*.py

docker restart e2e-asserter >/dev/null
sleep 3

run_and_report() {
  local case_path=$1
  local case_id=$2
  echo
  echo "================ $case_id ================"
  bash "$case_path"
  local rc=$?
  echo "---- $case_id exit=$rc"
  echo "---- L1 junit ($case_id):"
  cat "/tmp/tcp-mvp/$case_id/reports/$case_id/junit.xml" 2>/dev/null | head -20
  echo "---- status-verdict junit (statusA):"
  cat "/tmp/tcp-mvp/$case_id/reports/${case_id}-statusA/junit.xml" 2>/dev/null | head -30
  echo "---- status-verdict junit (statusB):"
  cat "/tmp/tcp-mvp/$case_id/reports/${case_id}-statusB/junit.xml" 2>/dev/null | head -30
  return $rc
}

overall=0
run_and_report tcp-mvp/case-j/mvp-b-j02.sh mvp-b-j02 || overall=$?
run_and_report tcp-mvp/case-j/mvp-b-j01.sh mvp-b-j01 || overall=$?
run_and_report tcp-mvp/case-j/mvp-b-j04.sh mvp-b-j04 || overall=$?

echo
echo "=== batch overall exit=$overall ==="
exit $overall
