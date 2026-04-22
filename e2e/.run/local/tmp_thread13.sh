#!/bin/sh
set -e
echo "=== all thread 13 log lines ==="
docker exec e2e-xboard sh -c 'grep "\[13\]" /opt/app/log/xboardRun.log | head -30'
echo
echo "=== all thread 12 log lines ==="
docker exec e2e-xboard sh -c 'grep "\[12\]" /opt/app/log/xboardRun.log | head -30'
echo
echo "=== command_executor lines ==="
docker exec e2e-xboard sh -c 'grep "command_executor" /opt/app/log/xboardRun.log | head -30'
echo
echo "=== tcp_transfer lines ==="
docker exec e2e-xboard sh -c 'grep "tcp_transfer" /opt/app/log/xboardRun.log | head -30'
echo
echo "=== xboard threads ==="
docker exec e2e-xboard sh -c 'ls /proc/1/task/ 2>/dev/null | wc -l; for t in /proc/1/task/*; do cat $t/comm 2>/dev/null; done | sort | uniq -c' || true
echo
echo "=== test TCP connect with python (if available) ==="
docker exec e2e-xboard sh -c 'which python python3 nc busybox 2>/dev/null'
echo "--- try wget probe with short timeout ---"
docker exec e2e-xboard sh -c 'time wget --timeout=3 --tries=1 -qO- http://172.31.77.10:5020 2>&1 | head -3'
