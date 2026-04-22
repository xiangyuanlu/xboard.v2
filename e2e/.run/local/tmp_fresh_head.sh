#!/bin/sh
set -e
echo "=== xboard run log full head ==="
docker exec e2e-xboard sh -c 'head -80 /opt/app/log/xboardRun.log'
echo
echo "=== xboard process tree ==="
docker exec e2e-xboard sh -c 'ps -ef 2>/dev/null || ps auxf 2>/dev/null' | head -30
echo
echo "=== xboard outbound to simctl test via /dev/tcp ==="
docker exec e2e-xboard sh -c 'timeout 3 sh -c "echo > /dev/tcp/172.31.77.10/5020 && echo CONNECTED"' || echo NOT_CONNECTED
