#!/usr/bin/env bash
set -uo pipefail

echo "=== asserter container + file ==="
docker ps --filter name=e2e-asserter --format 'table {{.Names}}\t{{.Status}}\t{{.CreatedAt}}'
docker exec e2e-asserter ls -la /work/xboard.jsonl
docker exec e2e-asserter wc -l /work/xboard.jsonl

echo
echo "=== asserter fd pointing at xboard.jsonl ==="
pid=$(docker exec e2e-asserter sh -c 'pidof asserter' 2>/dev/null)
echo "pid=$pid"
docker exec e2e-asserter sh -c "ls -la /proc/$pid/fd/ | grep xboard.jsonl || true"

echo
echo "=== tail 3 lines to see if live data is flowing ==="
docker exec e2e-asserter tail -n 3 /work/xboard.jsonl

echo
echo "=== host view via docker cp ==="
tmp=$(mktemp)
docker cp e2e-asserter:/work/xboard.jsonl "$tmp"
wc -l "$tmp"
echo "first 3 lines of copy:"
head -n 3 "$tmp"
rm -f "$tmp"
