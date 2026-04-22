#!/usr/bin/env bash
# netjuggler's netns was bound to a stale xboard container id. Recreate
# netjuggler so docker-compose re-resolves "service:e2e-xboard" to the
# live xboard netns, then re-verify.
set -uo pipefail
cd /root/e2e-run/deploy

echo "=== before ==="
docker inspect -f 'netjuggler NetworkMode={{.HostConfig.NetworkMode}}  SandboxKey={{.NetworkSettings.SandboxKey}}' e2e-netjuggler
docker inspect -f 'xboard     SandboxKey={{.NetworkSettings.SandboxKey}}' e2e-xboard

echo
echo "=== recreate netjuggler (force) ==="
docker-compose up -d --force-recreate --no-deps e2e-netjuggler

echo
echo "=== after ==="
docker inspect -f 'netjuggler NetworkMode={{.HostConfig.NetworkMode}}  SandboxKey={{.NetworkSettings.SandboxKey}}' e2e-netjuggler
docker inspect -f 'xboard     SandboxKey={{.NetworkSettings.SandboxKey}}' e2e-xboard

echo
echo "=== netjuggler now sees xboard's interfaces? ==="
docker exec e2e-netjuggler sh -c 'ip -br addr; ip -br route'

echo
echo "=== connectivity sanity ==="
docker exec e2e-netjuggler sh -c 'ping -c 2 -W 2 172.31.77.10 2>&1 | tail -4'
docker exec e2e-netjuggler sh -c 'nc -zvw3 172.31.77.10 5020 2>&1'

echo
echo "=== now iptables DROP really hurts ==="
docker exec e2e-netjuggler iptables -A OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler iptables -L OUTPUT -v -n | head -4
docker exec e2e-netjuggler sh -c 'nc -zvw3 172.31.77.10 5020 2>&1'
sleep 20
docker exec e2e-netjuggler iptables -L OUTPUT -v -n | head -4
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 600 ; echo
docker exec e2e-netjuggler iptables -D OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
sleep 20
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 600 ; echo
