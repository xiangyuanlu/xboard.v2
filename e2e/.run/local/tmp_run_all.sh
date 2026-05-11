#!/usr/bin/env bash
# Full tcp-mvp battery via run-all.sh
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/run-all.sh tcp-mvp/case-*/*.sh tcp-mvp/tools/*.py

bash tcp-mvp/run-all.sh
rc=$?

echo
echo "==================== aggregate JUnit ===================="
cat /root/e2e-run/artifacts/tcp-mvp/junit-aggregate.xml 2>/dev/null | head -80
echo
echo "==================== artifact tree ===================="
find /root/e2e-run/artifacts/tcp-mvp -maxdepth 3 -type d | sort
echo "rc=$rc"
exit "$rc"
