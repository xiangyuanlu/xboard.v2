#!/usr/bin/env bash
set -u
cd /tmp/xboard-chart
tar xzf chart.tgz
echo "=== values.yaml (full) ==="
cat xboard/values.yaml
echo
echo "=== values.tiny.yaml ==="
cat xboard/values.tiny.yaml
echo
echo "=== Chart.yaml ==="
cat xboard/Chart.yaml
echo
echo "=== templates/deploy/deployment.yaml ==="
cat xboard/templates/deploy/deployment.yaml
echo
echo "=== templates/deploy/service.yaml ==="
cat xboard/templates/deploy/service.yaml
echo
echo "=== templates/config/collect_ke.json (first 120 lines) ==="
sed -n '1,120p' xboard/templates/config/collect_ke.json
