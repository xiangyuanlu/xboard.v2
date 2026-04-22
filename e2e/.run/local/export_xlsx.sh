#!/usr/bin/env bash
set -u
IMG="192.168.3.175:5000/xtemplate.v2:1.8.1"
OUT=/tmp/e2e-xlsx-probe
rm -rf "$OUT" && mkdir -p "$OUT"

# Spin up a throw-away container *without* running xtemplate (sleep) so we can cp.
CID=$(docker create --entrypoint sleep "$IMG" 30)
echo "cid=$CID"

docker cp "$CID:/opt/app/others/driver-pv-storage/xtemplate.v2/." "$OUT/xtemplate.v2/" 2>&1 | tail -5
docker cp "$CID:/opt/app/etc/config/." "$OUT/xtemplate-etc-config/" 2>&1 | tail -5
docker rm "$CID" >/dev/null

echo "=== xtemplate tree ==="
find "$OUT/xtemplate.v2" -maxdepth 2 -type d
ls "$OUT/xtemplate.v2/import" | head -20

# Also fetch xboard image etc so we have agents.json etc.
CID2=$(docker create --entrypoint sleep 192.168.3.175:5000/xboard:2.5.4 30)
docker cp "$CID2:/opt/app/etc/config/." "$OUT/xboard-etc-config/" 2>&1 | tail -5
docker rm "$CID2" >/dev/null
echo "=== xboard etc/config ==="
ls "$OUT/xboard-etc-config" | head -40
