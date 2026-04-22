#!/bin/sh
set -x

echo "===== Current xboard config resources.json ====="
docker exec e2e-xboard cat /opt/app/config/resources.json 2>&1

echo "===== xboard template mount ls ====="
docker exec e2e-xboard ls -la /xbrother/app/xtemplate/ 2>&1 | head -30

echo "===== Find e2e_tcp_modbus.xlsx ====="
docker exec e2e-xboard find /xbrother /opt -name 'e2e_tcp_modbus*' 2>/dev/null | head -20

echo "===== xboard full log from start (first 200 lines) ====="
docker exec e2e-xboard sh -c 'head -n 200 /opt/app/log/xboardRun.log' 2>&1

echo "===== xboardErr.log ====="
docker exec e2e-xboard sh -c 'if [ -f /opt/app/log/xboardErr.log ]; then wc -l /opt/app/log/xboardErr.log; head -n 100 /opt/app/log/xboardErr.log; else echo no_err_log; fi' 2>&1

echo "===== /value query ====="
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/value?resource_id=e2e_tcp_1' 2>&1 || true
echo "---"
docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/collect/value?resource_id=e2e_tcp_1' 2>&1 || true

echo "===== xboard thread scheduler state ====="
docker exec e2e-xboard sh -c '
  for t in /proc/1/task/*; do
    name=$(cat "$t/comm" 2>/dev/null)
    state=$(awk "/^State/ {print \$2}" "$t/status" 2>/dev/null)
    wchan=$(cat "$t/wchan" 2>/dev/null)
    if [ "$name" = "collect" ] || [ "$name" = "xboard.v2" ]; then
      echo "tid=$(basename $t) name=$name state=$state wchan=$wchan"
    fi
  done
' 2>&1

echo "===== Look for BuildSpotsCommands / parseCommand / auto build logs ====="
docker exec e2e-xboard sh -c 'grep -nE "Build|addr is empty|read_commands|Spot|SpotBuilder|spotByIdx|CompileFunc|InitAddBoard|GetTemplate|BoardTemplate|board_template|readSpot|commnds_" /opt/app/log/xboardRun.log 2>/dev/null | head -80' 2>&1
