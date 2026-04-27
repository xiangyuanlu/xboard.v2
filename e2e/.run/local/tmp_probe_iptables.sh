#!/usr/bin/env bash
# Smoke the netjuggler fault-injection capability end-to-end:
#   1. baseline  → both boards healthy (status=1)
#   2. partition → iptables DROP xboard → simctl-tcp (172.31.77.10:5020)
#   3. wait SLA  → xboard should turn e2e_tcp_1 to status=255 while e2e_tcp_2
#                  must stay at status=1 (no cross-talk)
#   4. revert    → flush OUTPUT; e2e_tcp_1 should recover back to 1
#
# This is the MVP-B-F05 + MVP-B-R02 blueprint condensed into one probe — once
# the shape is confirmed we'll move it into per-case scripts under
# e2e/.run/local/tcp-mvp/.

set -euo pipefail

probe() {
  local label="$1" rid="$2"
  local body
  body="$(docker exec e2e-xboard wget -qO- \
        "http://127.0.0.1:6100/collect/value?resource_id=$rid" 2>/dev/null || true)"
  # Strip down to the spot-level status values. Two spots per board.
  local statuses
  statuses="$(printf '%s\n' "$body" | tr ',' '\n' | grep -o '"status":[0-9]\+' | paste -sd'|' -)"
  printf '[%s] rid=%-10s statuses=%s  raw_bytes=%d\n' "$label" "$rid" "${statuses:-<none>}" "${#body}"
}

sample_both() {
  local label="$1"
  probe "$label" e2e_tcp_1
  probe "$label" e2e_tcp_2
}

echo "=== T0 baseline ==="
sample_both "baseline"

echo
echo "=== T1 inject: iptables DROP to 172.31.77.10:5020 (from xboard netns) ==="
docker exec e2e-netjuggler iptables -A OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler iptables -S OUTPUT | head

echo
echo "=== T2 wait 45s then resample (xboard's TCP timeout=3000ms + 3 retries) ==="
for i in 15 30 45; do
  sleep 15
  sample_both "after-${i}s"
done

echo
echo "=== T3 revert ==="
docker exec e2e-netjuggler iptables -D OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP
docker exec e2e-netjuggler iptables -S OUTPUT | head

echo
echo "=== T4 recovery (wait 20s then resample) ==="
sleep 20
sample_both "recovered"

echo
echo "=== xboard recent error lines for e2e_tcp_1 ==="
docker exec e2e-xboard sh -c \
  'ls /opt/app/log 2>/dev/null; tail -n 40 /opt/app/log/error.log 2>/dev/null | grep -iE "e2e_tcp_1|status" || true'
