#!/bin/sh
set -xe

echo "===== Snapshot xboard.jsonl to host ====="
HOST_DIR=/tmp/e2e-mvp-report
rm -rf "$HOST_DIR"
mkdir -p "$HOST_DIR"
docker cp e2e-asserter:/work/xboard.jsonl "$HOST_DIR/xboard.jsonl"
wc -l "$HOST_DIR/xboard.jsonl"

echo "===== Run asserter verify in one-shot container (reuses work volume) ====="
docker run --rm \
  -v e2e-xboard-smoke_asserter_work:/work \
  -v "$HOST_DIR:/reports" \
  e2e-asserter:local \
  verify \
    --case=modbus-tcp-smoke \
    --xboard-trace=/work/xboard.jsonl \
    --reports-dir=/reports \
    --mode=ci \
    --layers=L1,L2,L4,L5 2>&1 | tee "$HOST_DIR/verify.stdout.log"
VERIFY_RC=${PIPESTATUS[0]}
echo "verify exit code: $VERIFY_RC"

echo "===== Report directory contents ====="
find "$HOST_DIR" -type f | head -50
for f in "$HOST_DIR"/modbus-tcp-smoke/*.xml "$HOST_DIR"/modbus-tcp-smoke/*.json; do
  if [ -f "$f" ]; then
    echo "--- $f ---"
    head -n 80 "$f"
    echo
  fi
done

# stage for SCP pickup
tar -czf /tmp/e2e-mvp-report.tar.gz -C /tmp e2e-mvp-report
ls -la /tmp/e2e-mvp-report.tar.gz

# do not fail the script even if verify returned non-zero; we want to see findings
exit 0
