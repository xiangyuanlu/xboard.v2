#!/usr/bin/env bash
# Rebuild ONLY the asserter image + recreate that one container, keeping the
# rest of the stack (xboard / simctl / netjuggler / nats) running. Then smoke
# the new --require-channels flag against the live trace.

set -euo pipefail

BUILD_CTX="/root/e2e-run"
COMPOSE_DIR="/root/e2e-run/deploy"
PROJECT="e2e-xboard-smoke"

echo "=== strip CRLF from asserter Go sources (just in case) ==="
find "$BUILD_CTX/asserter" -type f \( -name '*.go' -o -name '*.mod' -o -name '*.sum' \) -print0 \
  | xargs -0 sed -i 's/\r$//'

echo
echo "=== docker build e2e-asserter:local ==="
docker build --network=host \
  -t e2e-asserter:local \
  -f "$COMPOSE_DIR/Dockerfile.asserter" \
  "$BUILD_CTX"

echo
echo "=== compose up -d --no-deps --force-recreate e2e-asserter ==="
cd "$COMPOSE_DIR"
docker-compose -p "$PROJECT" -f docker-compose.yaml up -d --no-deps --force-recreate e2e-asserter

echo
echo "=== docker ps (e2e-*) ==="
docker ps --filter "name=e2e-" --format 'table {{.Names}}\t{{.Status}}\t{{.Image}}'

echo
echo "=== asserter verify --help (grep require-channels) ==="
docker exec e2e-asserter /usr/local/bin/asserter verify --help 2>&1 \
  | grep -A2 -i require-channels || echo "NOT FOUND"

echo
echo "=== asserter verify bad flag (should fail fast with typo) ==="
set +e
docker exec e2e-asserter sh -c '
  mkdir -p /tmp/smoke
  printf "%s\n" \
    "{\"ts\":0,\"src\":\"intent\",\"event\":\"case-start\"}" \
    "{\"ts\":30,\"src\":\"intent\",\"event\":\"case-end\"}" \
    "{\"ts\":1,\"src\":\"intent\",\"event\":\"set-value\",\"rid\":\"a\",\"value\":1.2}" \
    > /tmp/smoke/intent.jsonl
  printf "%s\n" \
    "{\"ts\":5,\"src\":\"http-collect\",\"rid\":\"a\",\"value\":1.2}" \
    "{\"ts\":5,\"src\":\"nats\",\"rid\":\"a\",\"value\":1.2}" \
    > /tmp/smoke/xboard.jsonl
  /usr/local/bin/asserter verify \
    --case smoke-typo \
    --xboard-trace /tmp/smoke/xboard.jsonl \
    --intent /tmp/smoke/intent.jsonl \
    --reports-dir /tmp/smoke/reports \
    --require-channels http_collect,nats
'
rc=$?
set -e
echo "=== [typo run exit=$rc, non-zero expected] ==="

echo
echo "=== asserter verify strict green (http-collect + nats) ==="
docker exec e2e-asserter /usr/local/bin/asserter verify \
  --case smoke-green \
  --xboard-trace /tmp/smoke/xboard.jsonl \
  --intent /tmp/smoke/intent.jsonl \
  --reports-dir /tmp/smoke/reports \
  --require-channels http-collect,nats

echo
echo "=== asserter verify strict fail (require mqtt that's absent) ==="
set +e
docker exec e2e-asserter /usr/local/bin/asserter verify \
  --case smoke-absent \
  --xboard-trace /tmp/smoke/xboard.jsonl \
  --intent /tmp/smoke/intent.jsonl \
  --reports-dir /tmp/smoke/reports \
  --require-channels http-collect,mqtt
rc=$?
set -e
echo "=== [absent-mqtt run exit=$rc, non-zero expected] ==="

echo
echo "=== summary.json of absent-mqtt run ==="
docker exec e2e-asserter cat /tmp/smoke/reports/smoke-absent/summary.json 2>/dev/null \
  | head -c 1500 || true
echo
echo "=== done ==="
