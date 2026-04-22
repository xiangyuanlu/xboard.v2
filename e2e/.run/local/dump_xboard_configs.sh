#!/usr/bin/env bash
set -u
for f in north.json env.json xboard.json apps.json agents.json; do
  echo "### /tmp/e2e-xlsx-probe/xboard-etc-config/$f ###"
  cat "/tmp/e2e-xlsx-probe/xboard-etc-config/$f" 2>&1
  echo
done
