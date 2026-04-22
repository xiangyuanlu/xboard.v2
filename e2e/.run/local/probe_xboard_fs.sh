#!/usr/bin/env bash
set -u
IMG="192.168.3.175:5000/xboard:2.5.4"

echo "--LS /opt/app--"
docker run --rm --entrypoint sh "$IMG" -c 'ls -la /opt/app/ 2>&1; echo ==BIN==; ls /opt/app/bin 2>&1; echo ==CFG==; ls /opt/app/config 2>&1; echo ==LIB==; ls /opt/app/lib 2>&1 | head -30; echo ==TOP==; ls -la / | head -40' 2>&1 | head -100

echo "--CONFIGS--"
docker run --rm --entrypoint sh "$IMG" -c 'for f in /opt/app/config/*.json; do echo "#### $f"; head -80 "$f"; echo; done' 2>&1 | head -200

echo "--DYNLIBS--"
docker run --rm --entrypoint sh "$IMG" -c 'ldd /opt/app/bin/xboard.v2 2>&1 | head -30; echo ==; ls /opt/app/lib | grep -Ei "nats|mqtt|modbus|xbrother" 2>&1' 2>&1 | head -60

echo "--HELM-CHART--"
mkdir -p /tmp/xboard-chart && cd /tmp/xboard-chart || exit 1
# OCI helm chart via registry raw manifest
MANIFEST=$(curl -s \
  -H 'Accept: application/vnd.oci.image.manifest.v1+json' \
  http://192.168.3.175:5000/v2/helm-charts/amd64/xboard/manifests/2.3.3)
echo "$MANIFEST" | head -20
DIGEST=$(echo "$MANIFEST" | python3 -c 'import sys,json; d=json.load(sys.stdin); print(d["layers"][0]["digest"])' 2>/dev/null)
echo "digest=$DIGEST"
if [ -n "$DIGEST" ]; then
  curl -s "http://192.168.3.175:5000/v2/helm-charts/amd64/xboard/blobs/$DIGEST" -o chart.tgz
  ls -la chart.tgz
  tar -tzf chart.tgz 2>&1 | head -30
fi
