#!/usr/bin/env bash
set -uo pipefail

echo "=== current state ==="
docker inspect -f 'netjuggler NetMode={{.HostConfig.NetworkMode}}' e2e-netjuggler
docker inspect -f 'xboard     id={{.Id}}' e2e-xboard

echo
echo "=== force-remove netjuggler, re-run bound to live xboard id ==="
docker rm -f e2e-netjuggler >/dev/null 2>&1 || true
XBOARD_ID=$(docker inspect -f '{{.Id}}' e2e-xboard)
docker run -d \
  --name e2e-netjuggler \
  --network="container:${XBOARD_ID}" \
  --cap-add=NET_ADMIN \
  --cap-add=NET_RAW \
  --privileged \
  --restart unless-stopped \
  --entrypoint /sbin/tini \
  e2e-netjuggler:local -- sleep infinity

echo
echo "=== verify ==="
docker inspect -f 'netjuggler NetMode={{.HostConfig.NetworkMode}}' e2e-netjuggler

echo
echo "=== interfaces now ==="
docker exec e2e-netjuggler sh -c 'ip -br addr; ip -br route'

echo
echo "=== connectivity sanity ==="
docker exec e2e-netjuggler sh -c 'ping -c 2 -W 2 172.31.77.10 2>&1 | tail -4'
docker exec e2e-netjuggler sh -c 'nc -zvw3 172.31.77.10 5020 2>&1'

echo
echo "=== DROP rule trial ==="
docker exec e2e-netjuggler iptables -F OUTPUT
docker exec e2e-netjuggler iptables -A OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler sh -c 'nc -zvw3 172.31.77.10 5020 2>&1'
sleep 18
docker exec e2e-netjuggler iptables -L OUTPUT -v -n | head -4
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 400 ; echo
docker exec e2e-netjuggler iptables -F OUTPUT
sleep 20
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 400 ; echo
