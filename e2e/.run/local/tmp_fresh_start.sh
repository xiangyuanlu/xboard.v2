#!/bin/sh
set -e
cd /root/e2e-run/deploy
echo "=== full down -v ==="
docker-compose -p e2e-xboard-smoke down -v --remove-orphans 2>&1 | tail -5
echo
echo "=== up -d ==="
docker-compose -p e2e-xboard-smoke up -d 2>&1 | tail -10
echo
sleep 15
echo "=== ps ==="
docker ps --filter name=e2e- --format 'table {{.Names}}\t{{.Status}}'
echo
echo "=== current xboard connection state ==="
docker exec e2e-xboard sh -c 'cat /proc/net/tcp 2>&1 | head -15' || true
echo
echo "=== simctl trace after 10s ==="
sleep 5
docker exec e2e-simctl-tcp sh -c 'wc -l /var/log/simctl/tcp.sim.jsonl; tail -20 /var/log/simctl/tcp.sim.jsonl'
echo
echo "=== simctl logs ==="
docker logs e2e-simctl-tcp 2>&1 | tail -15
echo
echo "=== xboard run log tail ==="
docker exec e2e-xboard sh -c 'tail -50 /opt/app/log/xboardRun.log'
echo
echo "=== xboard error log tail ==="
docker exec e2e-xboard sh -c 'tail -20 /opt/app/log/xboardError.log'
echo
echo "=== value probe ==="
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/value?resource_id=e2e_tcp_1' 2>&1 | head -c 800
echo
