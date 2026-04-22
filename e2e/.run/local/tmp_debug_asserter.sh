#!/usr/bin/env bash
# Diagnose why the second smoke run left /work/xboard.jsonl at 0 bytes.
# Hypothesis: `: > /work/xboard.jsonl` truncated the inode but the asserter
# writer is still writing to offset 169512 (pre-truncate EOF), so the file
# becomes sparse. Check.

set -uo pipefail

echo "=== asserter container info ==="
docker ps --filter "name=e2e-asserter" --format 'table {{.Names}}\t{{.Status}}\t{{.Image}}\t{{.CreatedAt}}'

echo
echo "=== asserter last 40 log lines ==="
docker logs --tail 40 e2e-asserter

echo
echo "=== /work/xboard.jsonl size (apparent vs actual) ==="
docker exec e2e-asserter sh -c 'ls -la /work/xboard.jsonl ; stat -c "blocks=%b size=%s" /work/xboard.jsonl'

echo
echo "=== fd offset of asserter writer (readlink+procfs) ==="
pid=$(docker exec e2e-asserter pidof asserter 2>/dev/null || true)
echo "asserter pid=$pid"
if [[ -n "$pid" ]]; then
  docker exec e2e-asserter sh -c "ls -la /proc/$pid/fd/ 2>/dev/null | grep -E 'xboard.jsonl|work' | head"
  docker exec e2e-asserter sh -c "cat /proc/$pid/fdinfo/*(N) 2>/dev/null" || true
  docker exec e2e-asserter sh -c "
    for fd in /proc/$pid/fd/*; do
      tgt=\$(readlink \$fd 2>/dev/null || true)
      if echo \"\$tgt\" | grep -q xboard.jsonl; then
        echo \"FD=\$fd -> \$tgt\"
        fdnum=\$(basename \$fd)
        cat /proc/$pid/fdinfo/\$fdnum
      fi
    done
  "
fi

echo
echo "=== emit one fresh row via docker and see what happens ==="
before=$(docker exec e2e-asserter wc -c </work/xboard.jsonl 2>/dev/null)
echo "size before=$before"
sleep 5
after=$(docker exec e2e-asserter wc -c </work/xboard.jsonl 2>/dev/null)
echo "size after (5s later)=$after"

echo
echo "=== sanity: wait 15s for fresh data ==="
sleep 15
after2=$(docker exec e2e-asserter wc -c </work/xboard.jsonl 2>/dev/null)
echo "size 20s later=$after2"

if [[ "$after2" -gt 0 ]]; then
  echo "=== tail 3 lines ==="
  docker exec e2e-asserter tail -n 3 /work/xboard.jsonl
fi
