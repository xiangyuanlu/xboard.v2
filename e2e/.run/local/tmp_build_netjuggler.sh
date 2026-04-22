#!/usr/bin/env bash
# Quick dry-run: build just the netjuggler image on the remote host to confirm
# the alpine package names (iptables-legacy vs iptables, iproute2-tc, etc.) and
# that we have outbound access to dl-cdn.alpinelinux.org from env-dev.
#
# We intentionally do NOT bring the compose stack up here — the goal is to fail
# fast if the Dockerfile is wrong before touching the running xboard leg.

set -euo pipefail

cd /root/e2e-run/deploy

echo "[netjuggler-check] docker build -t e2e-netjuggler:local ..."
# Build context is the e2e/ dir since our other images expect it, but netjuggler
# only needs the Dockerfile itself — use deploy/ as ctx to keep uploads tiny.
docker build --network=host \
  -t e2e-netjuggler:local \
  -f /root/e2e-run/deploy/Dockerfile.netjuggler \
  /root/e2e-run/deploy

echo
echo "[netjuggler-check] toolbelt inside image:"
docker run --rm --entrypoint sh e2e-netjuggler:local -c '
  set -e
  echo "--- iptables ---"; iptables --version
  echo "--- tc ---";       tc -V
  echo "--- socat ---";    socat -V | head -n 1
  echo "--- dig ---";      dig -v
  echo "--- tcpdump ---";  tcpdump --version 2>&1 | head -n 1
  echo "--- curl ---";     curl --version | head -n 1
  echo "--- nc ---";       nc -h 2>&1 | head -n 1 || true
'

echo "[netjuggler-check] OK"
