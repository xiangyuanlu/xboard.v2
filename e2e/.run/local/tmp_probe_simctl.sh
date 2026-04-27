#!/usr/bin/env bash
set -uo pipefail

echo "=== /v1/status ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/status' | head -c 800 ; echo

echo
echo "=== /v1/points ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/points' | head -c 400 ; echo

echo
echo "=== inject error_rate=3000 ==="
docker exec e2e-simctl-tcp sh -c "wget -qO- --header='Content-Type: application/json' --post-data='{\"error_rate\":3000,\"scope\":\"all\"}' http://127.0.0.1:9090/v1/inject" | head -c 400 ; echo

echo
echo "=== /v1/status after inject ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/status' | head -c 400 ; echo

echo
echo "=== revert ==="
docker exec e2e-simctl-tcp sh -c "wget -qO- --post-data='{}' http://127.0.0.1:9090/v1/inject/revert" | head -c 200 ; echo

echo
echo "=== /v1/status after revert ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/status' | head -c 400 ; echo
