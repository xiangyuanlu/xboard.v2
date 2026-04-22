#!/bin/sh
set -e
echo "=== current config in container ==="
docker exec e2e-xboard sh -c 'cat /opt/app/config/resources.json'
echo
echo "=== last 80 lines of xboardRun.log (most recent run) ==="
docker exec e2e-xboard sh -c 'tail -80 /opt/app/log/xboardRun.log'
echo
echo "=== grep relevant markers ==="
docker exec e2e-xboard sh -c 'grep -n "modbus.cpp:180\|Transfer:\|getaddrinfo\|status is\|tcp_transfer\|board e2e_tcp" /opt/app/log/xboardRun.log | tail -30' || true
echo
echo "=== value probe ==="
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/value?resource_id=e2e_tcp_1' 2>&1 | head -c 800
echo
echo "=== simctl ctrl /v1/health ==="
docker exec e2e-simctl-tcp wget -qO- 'http://127.0.0.1:9090/v1/health' 2>&1 | head -c 400 || true
