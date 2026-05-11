#!/bin/sh
set -x

echo "===== xboard container state ====="
docker inspect -f '{{.State.Status}} {{.State.StartedAt}}' e2e-xboard || true

echo "===== xboardRun.log tail (last 80 lines) ====="
docker exec e2e-xboard sh -c 'tail -n 80 /opt/app/log/xboardRun.log' 2>&1 || true

echo "===== Search for modbus_command_builder lines ====="
docker exec e2e-xboard sh -c "grep -n 'modbus_command_builder\|BuildSpotsCommands\|read_commands\|Build Cmd' /opt/app/log/xboardRun.log | head -50" 2>&1 || true

echo "===== Search for scheduler_worker and Reset ====="
docker exec e2e-xboard sh -c "grep -n 'scheduler_worker\|Reset\|thread has been\|thread num is\|Concurrency\|start.*threads' /opt/app/log/xboardRun.log | head -50" 2>&1 || true

echo "===== Search for PublishValue failed ====="
docker exec e2e-xboard sh -c "grep -n 'PublishValue\|Publish.*fail' /opt/app/log/xboardRun.log | head -30" 2>&1 || true

echo "===== Search for command_executor / transfer / connect ====="
docker exec e2e-xboard sh -c "grep -in 'command_executor\|tcp_transfer\|Connect\|Send\|Recv\|Exec' /opt/app/log/xboardRun.log | head -30" 2>&1 || true

echo "===== Check netstat on xboard to 172.31.77.10:5020 ====="
docker exec e2e-xboard sh -c 'ss -tnp 2>/dev/null || netstat -tn 2>/dev/null | head -30' 2>&1 || true

echo "===== simctl trace tail (any modbus req?) ====="
docker exec e2e-simctl-tcp sh -c 'test -f /work/trace.jsonl && wc -l /work/trace.jsonl && tail -n 30 /work/trace.jsonl || echo "no trace"' 2>&1 || true

echo "===== simctl listening socket ====="
docker exec e2e-simctl-tcp sh -c 'ss -lntp 2>/dev/null || netstat -lntp 2>/dev/null' 2>&1 || true

echo "===== From xboard netns, can we reach simctl :5020? ====="
docker exec e2e-xboard sh -c 'timeout 2 nc -zv 172.31.77.10 5020 2>&1; echo exit=$?' 2>&1 || true
