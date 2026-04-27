#!/usr/bin/env bash
# Rerun mvp-b-f05 after the netjuggler rebind + lib.sh netns-guard fix.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-f/*.sh tcp-mvp/tools/*.py

# Reset asserter trace file cleanly for a fresh per-case slice.
docker restart e2e-asserter >/dev/null
sleep 3

echo "=== running mvp-b-f05 (expects fault window ≥ 15s to flip status) ==="
bash tcp-mvp/case-f/mvp-b-f05.sh
echo "=== mvp-b-f05 exit = $? ==="

echo
echo "=== status-verdict JUnit summary ==="
cat /tmp/tcp-mvp/mvp-b-f05/reports/mvp-b-f05-status/junit.xml 2>/dev/null | head -80 || echo "(no file)"
echo
echo "=== assert (L1) JUnit summary ==="
cat /tmp/tcp-mvp/mvp-b-f05/reports/mvp-b-f05/junit.xml 2>/dev/null | head -30 || echo "(no file)"
