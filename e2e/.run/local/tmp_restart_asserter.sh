#!/usr/bin/env bash
# Previous `up --no-deps --force-recreate e2e-asserter` was torpedoed by the
# known docker-compose behaviour: when a dependant uses `network_mode:
# service:<name>`, partial up can lose the ref. Fix: `docker rm` the stale
# "Created" asserter container, then `up -d` the WHOLE project. Compose
# only recreates images whose hash changed (asserter), the rest stay up.

set -euo pipefail

COMPOSE_DIR="/root/e2e-run/deploy"
PROJECT="e2e-xboard-smoke"

echo "=== state pre-fix ==="
docker ps -a --filter "name=e2e-asserter" --format 'table {{.Names}}\t{{.Status}}\t{{.Image}}'

echo
echo "=== asserter already running? skip rebuild then ==="
if docker ps --filter "name=e2e-asserter" --format '{{.Status}}' | grep -q '^Up'; then
  echo "already up"
else
  echo "remove stale asserter + compose up"
  docker rm -f e2e-asserter 2>/dev/null || true
  cd "$COMPOSE_DIR"
  docker-compose -p "$PROJECT" -f docker-compose.yaml up -d
  sleep 3
fi

echo
echo "=== state post-fix ==="
docker ps --filter "name=e2e-" --format 'table {{.Names}}\t{{.Status}}\t{{.Image}}'

echo
echo "=== asserter verify --help (grep require-channels) ==="
docker exec e2e-asserter /usr/local/bin/asserter verify --help 2>&1 \
  | grep -A3 -i 'require-channels' || echo "NOT FOUND"

echo
echo "=== prep smoke fixtures (TS=20 so events land inside steady window) ==="
# Without --sim-doc, the engine defaults scanMs=5000 → cold-boot convergence
# window ≈ 11s. Push event TS to 20s, well inside [11, 60).
docker exec e2e-asserter sh -c '
  mkdir -p /tmp/smoke
  printf "%s\n" \
    "{\"ts\":0,\"src\":\"intent\",\"event\":\"case-start\"}" \
    "{\"ts\":60,\"src\":\"intent\",\"event\":\"case-end\"}" \
    "{\"ts\":1,\"src\":\"intent\",\"event\":\"set-value\",\"rid\":\"a\",\"value\":1.2}" \
    > /tmp/smoke/intent.jsonl
  printf "%s\n" \
    "{\"ts\":20,\"src\":\"http-collect\",\"rid\":\"a\",\"value\":1.2}" \
    "{\"ts\":20,\"src\":\"nats\",\"rid\":\"a\",\"value\":1.2}" \
    > /tmp/smoke/xboard.jsonl
  echo "fixtures ready"
'

echo
echo "=== smoke: typo must fail fast ==="
set +e
docker exec e2e-asserter /usr/local/bin/asserter verify \
    --case smoke-typo \
    --xboard-trace /tmp/smoke/xboard.jsonl \
    --intent /tmp/smoke/intent.jsonl \
    --reports-dir /tmp/smoke/reports \
    --require-channels http_collect,nats 2>&1 | head -n 4
rc=$?
set -e
echo "typo_run_exit=$rc (expect non-zero)"

echo
echo "=== smoke: strict green ==="
docker exec e2e-asserter /usr/local/bin/asserter verify \
  --case smoke-green \
  --xboard-trace /tmp/smoke/xboard.jsonl \
  --intent /tmp/smoke/intent.jsonl \
  --reports-dir /tmp/smoke/reports \
  --require-channels http-collect,nats
echo "green_run_exit=$? (expect 0)"

echo
echo "=== smoke: strict fail (absent mqtt) ==="
set +e
docker exec e2e-asserter /usr/local/bin/asserter verify \
  --case smoke-absent \
  --xboard-trace /tmp/smoke/xboard.jsonl \
  --intent /tmp/smoke/intent.jsonl \
  --reports-dir /tmp/smoke/reports \
  --require-channels http-collect,mqtt 2>&1
rc=$?
set -e
echo "absent_run_exit=$rc (expect non-zero)"

echo
echo "=== summary.json of absent-mqtt ==="
docker exec e2e-asserter sh -c 'cat /tmp/smoke/reports/smoke-absent/summary.json 2>/dev/null | head -c 1200'
echo
