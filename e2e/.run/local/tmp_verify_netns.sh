#!/usr/bin/env bash
# Verify whether netjuggler really shares xboard's netns, or we got
# an undetected compose-level fallback to its own netns.
set -uo pipefail

echo "=== docker inspect e2e-netjuggler NetworkMode ==="
docker inspect -f '{{.HostConfig.NetworkMode}}' e2e-netjuggler
docker inspect -f '{{.NetworkSettings.SandboxKey}}' e2e-netjuggler

echo
echo "=== docker inspect e2e-xboard SandboxKey ==="
docker inspect -f '{{.NetworkSettings.SandboxKey}}' e2e-xboard

echo
echo "=== interfaces inside netjuggler vs xboard vs simctl ==="
for c in e2e-netjuggler e2e-xboard e2e-simctl-tcp; do
  echo "--- $c ---"
  docker exec "$c" sh -c 'ip -br addr 2>/dev/null || ifconfig 2>/dev/null | head -30'
  echo "  routes:"
  docker exec "$c" sh -c 'ip -br route 2>/dev/null || route -n 2>/dev/null | head -10'
done

echo
echo "=== from netjuggler: ping simctl IP ==="
docker exec e2e-netjuggler sh -c 'ping -c 2 -W 2 172.31.77.10 2>&1 | head -6 || true'

echo
echo "=== from xboard: is 172.31.77.10:5020 open? (use busybox nc) ==="
docker exec e2e-xboard sh -c 'nc -zvw3 172.31.77.10 5020 2>&1 | head -5 || true'
docker exec e2e-xboard sh -c 'wget -qO- --timeout=3 http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1 2>&1 | head -c 300 ; echo'

echo
echo "=== tcpdump from netjuggler while xboard polls simctl ==="
docker exec -d e2e-netjuggler sh -c 'tcpdump -i any -nn "host 172.31.77.10 and port 5020" -c 6 -w /tmp/cap.pcap 2>/dev/null'
sleep 6
docker exec e2e-netjuggler sh -c 'tcpdump -r /tmp/cap.pcap -nn 2>&1 | head -20; rm -f /tmp/cap.pcap'
