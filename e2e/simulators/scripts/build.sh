#!/usr/bin/env bash
# build.sh – compiles bin/simctl so run.sh wrappers don't pay the "go run"
# startup cost. Idempotent; run once per checkout or after `git pull`.
set -euo pipefail

SIM_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${SIMCTL_OUT:-$SIM_ROOT/bin/simctl}"

mkdir -p "$(dirname "$OUT")"

cd "$SIM_ROOT"
echo "[build.sh] building $OUT"
CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o "$OUT" ./cmd/simctl
echo "[build.sh] done ($(du -h "$OUT" | awk '{print $1}'))"
