#!/bin/sh
set -x

echo "===== Docker network list ====="
docker network ls

echo "===== Compose network inspect ====="
for n in $(docker network ls --format '{{.Name}}' | grep -E 'e2e'); do
  echo "--- $n ---"
  docker network inspect --format '{{json .Containers}}' "$n"
done

echo "===== xboard nats publish activity ====="
docker exec e2e-xboard sh -c 'grep -nE "PushValue|nats_center|nats_client.*Publish|UpdateOption|Recv.*running|SpotValue" /opt/app/log/xboardRun.log | head -80' 2>&1

echo "===== Use the asserter container itself (no extra image) to probe NATS ====="
docker exec e2e-asserter sh -c 'wget -qO- http://172.31.77.20:8222/varz 2>/dev/null | head -c 500; echo' 2>&1 || true

echo "===== NATS /connz ====="
docker exec e2e-asserter sh -c 'wget -qO- http://172.31.77.20:8222/connz 2>/dev/null | head -c 2000; echo' 2>&1 || true

echo "===== NATS /subsz ====="
docker exec e2e-asserter sh -c 'wget -qO- http://172.31.77.20:8222/subsz 2>/dev/null | head -c 2000; echo' 2>&1 || true

echo "===== asserter xboard.jsonl: nats-source events count ====="
docker exec e2e-asserter sh -c 'grep -c "\"src\":\"nats\"" /work/xboard.jsonl || echo 0' 2>&1

echo "===== First nats events in xboard.jsonl ====="
docker exec e2e-asserter sh -c 'grep "\"src\":\"nats\"" /work/xboard.jsonl | head -5' 2>&1
