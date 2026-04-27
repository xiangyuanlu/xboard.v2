#!/bin/sh
set -e
echo "=== simctl container logs full ==="
docker logs e2e-simctl-tcp 2>&1 | tail -40
echo
echo "=== simctl trace tail ==="
docker exec e2e-simctl-tcp sh -c 'wc -l /var/log/simctl/tcp.sim.jsonl; tail -15 /var/log/simctl/tcp.sim.jsonl'
echo
echo "=== simctl ctrl health ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/health; echo'
echo
echo "=== simctl ctrl points ==="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/points/0x04/30001; echo'
echo
echo "=== listening sockets in simctl ==="
docker exec e2e-simctl-tcp sh -c 'netstat -ltnp 2>/dev/null | head -10; ss -ltn 2>/dev/null | head -10' || true
