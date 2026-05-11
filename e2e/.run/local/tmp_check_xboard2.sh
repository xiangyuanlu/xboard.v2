#!/bin/sh
set -e
echo "=== lines 3585-3680 of xboardRun.log (new startup block) ==="
docker exec e2e-xboard sh -c 'sed -n "3585,3680p" /opt/app/log/xboardRun.log'
echo
echo "=== error log tail ==="
docker exec e2e-xboard sh -c 'tail -40 /opt/app/log/xboardError.log'
echo
echo "=== simctl trace head ==="
docker exec e2e-simctl-tcp sh -c 'tail -10 /var/log/simctl/tcp.sim.jsonl 2>/dev/null' || true
echo
echo "=== simctl logs ==="
docker logs e2e-simctl-tcp 2>&1 | tail -20
