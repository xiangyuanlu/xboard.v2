#!/usr/bin/env bash
# Run the v2 bootstrap (adds e2e-simctl-tcp-2 + e2e-netjuggler). Keep output
# deliberately chatty so we can diff against prior runs.

set -euo pipefail

cd /root/e2e-run

echo "=== [bootstrap v2] starting $(date -Is) ==="
bash /root/e2e-run/deploy/scripts/remote-bootstrap.sh

echo
echo "=== docker ps (e2e-*) ==="
docker ps --filter "name=e2e-" --format 'table {{.Names}}\t{{.Status}}\t{{.Image}}'

echo
echo "=== netjuggler sanity ==="
docker exec e2e-netjuggler sh -c '
  echo "[netns shared with xboard?]"
  readlink /proc/1/ns/net
  echo "[routes seen:]"
  ip route
  echo "[reach simctl-tcp (172.31.77.10:5020)?]"
  nc -zv 172.31.77.10 5020 2>&1 | head -n 2
  echo "[reach simctl-tcp-2 (172.31.77.11:5020)?]"
  nc -zv 172.31.77.11 5020 2>&1 | head -n 2
  echo "[reach nats (172.31.77.20:4222)?]"
  nc -zv 172.31.77.20 4222 2>&1 | head -n 2
'

echo
echo "=== xboard /collect/value e2e_tcp_1 sample ==="
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' | head -c 400 || true
echo
echo "=== xboard /collect/value e2e_tcp_2 sample ==="
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_2' | head -c 400 || true
echo
echo "=== [bootstrap v2] done $(date -Is) ==="
