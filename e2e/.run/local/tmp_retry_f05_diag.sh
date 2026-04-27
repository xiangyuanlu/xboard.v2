#!/usr/bin/env bash
# Retry F05 with in-case diagnostics to prove whether iptables DROP is
# really blocking xboard→simctl traffic, or whether we hit an Alpine
# iptables-legacy vs iptables-nft dual-backend trap.
set -uo pipefail
cd /root/e2e-run

find tcp-mvp -type f \( -name '*.sh' -o -name '*.py' \) -print0 \
  | xargs -0 sed -i 's/\r$//'
chmod +x tcp-mvp/case-f/*.sh tcp-mvp/tools/*.py

echo "=== netjuggler image iptables backend? ==="
docker exec e2e-netjuggler sh -c 'iptables --version; iptables-save 2>/dev/null | head -20 || true; which iptables-legacy || echo no-legacy'

echo
echo "=== cleaning any stale rule ==="
docker exec e2e-netjuggler iptables -F OUTPUT || true
docker exec e2e-netjuggler iptables -S OUTPUT

echo
echo "=== baseline connectivity (should succeed) ==="
docker exec e2e-netjuggler sh -c 'nc -zv 172.31.77.10 5020 2>&1' || true

echo
echo "=== inject DROP rule, confirm, poke ==="
docker exec e2e-netjuggler iptables -A OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler iptables -S OUTPUT
docker exec e2e-netjuggler sh -c 'nc -zvw3 172.31.77.10 5020 2>&1' || true
docker exec e2e-netjuggler sh -c 'iptables -L OUTPUT -v -n' 2>&1 | head -20

echo
echo "=== wait 25s during DROP ==="
sleep 25

echo "=== mid-fault: is the rule still there + hitting packets? ==="
docker exec e2e-netjuggler iptables -L OUTPUT -v -n 2>&1 | head -6

echo
echo "=== mid-fault: xboard /collect/value for e2e_tcp_1 ==="
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 600 ; echo

echo
echo "=== wait 25s more ==="
sleep 25

echo "=== late-fault: status field via collect API ==="
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 600 ; echo

echo
echo "=== revert rule + confirm ==="
docker exec e2e-netjuggler iptables -D OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler iptables -S OUTPUT
sleep 25
docker exec e2e-xboard wget -qO- --timeout=3 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 | head -c 600 ; echo
