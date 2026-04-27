#!/usr/bin/env bash
set -u

echo "--CATALOG-NATS--"
curl -s 'http://192.168.3.175:5000/v2/_catalog?n=2000' | python3 -c '
import sys, json
d = json.load(sys.stdin)
for r in d["repositories"]:
    if any(k in r.lower() for k in ("board", "mqtt", "nats", "modbus")):
        print(r)
'

echo "--XBOARD-TAG-PROBES--"
for r in xboard xboard.v2 amd64/xboard arm64/xboard arm/xboard \
         helm-charts/amd64/xboard helm-charts/arm64/xboard; do
  out=$(curl -s "http://192.168.3.175:5000/v2/${r}/tags/list" 2>&1)
  echo "### ${r}: ${out}"
done

echo "--HELM-CHART-PROBE--"
for tag in latest 1.0.0 v1 0.1.0; do
  code=$(curl -s -o /dev/null -w '%{http_code}' \
    -H 'Accept: application/vnd.oci.image.manifest.v1+json' \
    "http://192.168.3.175:5000/v2/helm-charts/amd64/xboard/manifests/${tag}")
  echo "helm-charts/amd64/xboard:${tag} -> ${code}"
done
