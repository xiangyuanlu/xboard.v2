#!/bin/sh
set -x

echo "===== asserter container ====="
docker ps --filter name=e2e-asserter --format 'table {{.Names}}\t{{.Status}}'

echo "===== asserter logs ====="
docker logs --tail 50 e2e-asserter 2>&1

echo "===== xboard.jsonl summary ====="
docker exec e2e-asserter sh -c '
  f=/work/xboard.jsonl
  wc -l "$f" || true
  echo "--- source counts ---"
  for s in http-value http-collect nats mqtt sim intent; do
    c=$(grep -c "\"src\":\"$s\"" "$f" || echo 0)
    echo "  $s = $c"
  done
  echo "--- last http-collect events (3) ---"
  grep "\"src\":\"http-collect\"" "$f" | tail -3
  echo "--- last http-value events (3) ---"
  grep "\"src\":\"http-value\"" "$f" | tail -3
  echo "--- last nats events (3) ---"
  grep "\"src\":\"nats\"" "$f" | tail -3
  echo "--- error/reason events (10) ---"
  grep "\"reason\":" "$f" | tail -10
'
