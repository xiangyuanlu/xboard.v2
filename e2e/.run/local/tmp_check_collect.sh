#!/bin/sh
set -e
echo "=== all e2e_tcp_1 related lines after 09:43 ==="
docker exec e2e-xboard sh -c 'grep "e2e_tcp_1\|board_state\|command_executor\|tcp_transfer\|modbus\|Board\|board " /opt/app/log/xboardRun.log | grep "09:4[3-9]" | head -80'
echo
echo "=== error log full ==="
docker exec e2e-xboard sh -c 'cat /opt/app/log/xboardError.log'
echo
echo "=== debug log tail ==="
docker exec e2e-xboard sh -c 'tail -40 /opt/app/log/xboardDebug.log 2>/dev/null' || true
echo
echo "=== tcp connect test from xboard to simctl ==="
docker exec e2e-xboard sh -c 'wget -qO- http://172.31.77.10:5020 2>&1 | head -3; nc -z -v 172.31.77.10 5020 2>&1 || echo "no nc"'
