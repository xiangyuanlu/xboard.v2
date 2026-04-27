#!/usr/bin/env bash
# Drive tcp-mvp/smoke-lib.sh on the remote host: strip CRLF, run it, show
# its exit code and the tail of the produced intent.jsonl.

set -uo pipefail

cd /root/e2e-run

echo "=== strip CRLF from tcp-mvp/ ==="
find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'

echo
echo "=== restart asserter to recover dangling trace fd ==="
# A previous smoke accidentally unlinked /work/xboard.jsonl (via a busybox
# `: > file` redirect); the writer still holds an fd on the deleted inode.
# Restart to reopen the live file. Use `docker restart` rather than compose
# recreate because the latter trips the known `network_mode: service:`
# partial-up bug.
docker restart e2e-asserter
sleep 5
docker exec e2e-asserter ls -la /work/xboard.jsonl || true

echo
echo "=== run smoke-lib.sh ==="
chmod +x tcp-mvp/*.sh
bash tcp-mvp/smoke-lib.sh
rc=$?
echo "smoke_exit=$rc"

echo
echo "=== post-run artifact listing ==="
ls -la /root/e2e-run/artifacts/tcp-mvp/tcp-mvp-smoke/ 2>/dev/null || echo "(no artifacts)"

exit $rc
