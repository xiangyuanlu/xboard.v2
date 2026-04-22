#!/bin/sh
set -x

echo "===== NATS: subscribe on xboard subject for 5s via docker ====="
docker run --rm --network e2e_net synadia/nats-box:latest \
  nats --server nats://172.31.77.20:4222 sub --count=5 --wait=5s 'xboard.>' 2>&1 || true

echo "===== NATS: also try bare subject 'xboard' ====="
timeout 6 docker run --rm --network e2e_net synadia/nats-box:latest \
  nats --server nats://172.31.77.20:4222 sub --count=5 --wait=5s 'xboard' 2>&1 || true
timeout 6 docker run --rm --network e2e_net synadia/nats-box:latest \
  nats --server nats://172.31.77.20:4222 sub --count=5 --wait=5s '>' 2>&1 || true

echo "===== asserter logs ====="
docker logs --tail 80 e2e-asserter 2>&1 | head -100

echo "===== asserter work dir contents ====="
docker exec e2e-asserter sh -c 'ls -la /work; for f in /work/*.jsonl /work/*.xml /work/*.json /work/*.html; do if [ -f "$f" ]; then echo "---- $f (first 20 lines) ----"; head -n 20 "$f"; fi; done' 2>&1

echo "===== simctl logs tail ====="
docker logs --tail 60 e2e-simctl-tcp 2>&1 | head -80

echo "===== simctl health check ====="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/health || true' 2>&1

echo "===== simctl /v1/points/0 ====="
docker exec e2e-simctl-tcp sh -c 'wget -qO- http://127.0.0.1:9090/v1/points/0 || true' 2>&1

echo "===== Inspect /collect/value snapshot 3x ====="
for i in 1 2 3; do
  echo "-- snapshot $i --"
  docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 || true
  echo
  sleep 2
done
