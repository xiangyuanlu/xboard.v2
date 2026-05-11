#!/usr/bin/env bash
# Smoke-run the two R cases.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-r/*.sh tcp-mvp/tools/*.py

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
  for sub in $(ls /tmp/tcp-mvp/$case_id/reports/ 2>/dev/null); do
    echo "---- $case_id/$sub/junit.xml:"
    cat "/tmp/tcp-mvp/$case_id/reports/$sub/junit.xml" 2>/dev/null | head -30
  done
  return $rc
}

overall=0
run_and_report tcp-mvp/case-r/mvp-b-r01.sh mvp-b-r01 || overall=$?
run_and_report tcp-mvp/case-r/mvp-b-r02.sh mvp-b-r02 || overall=$?

echo
echo "=== R batch overall exit=$overall ==="
exit $overall
