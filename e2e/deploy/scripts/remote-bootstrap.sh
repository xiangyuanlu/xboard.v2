#!/usr/bin/env bash
# Remote bootstrap for the xboard E2E Modbus TCP + RTU smoke stack.
#
# Runs on 192.168.3.175 inside /opt/e2e-run (uploaded by the host via
# ssh_exec.py put-dir). Requires docker + docker compose available.
#
# Flow:
#   1. Ensure registry login isn't required (image is public on internal 5000).
#   2. Login to registry if $E2E_REGISTRY_USER is set.
#   3. Build the three local images (xboard-e2e, simctl, asserter).
#   4. Bring the compose stack up in detached mode.
#   5. Wait up to ~60s for xboard's HTTP /value to answer.
#
# Idempotent: safe to rerun; each step `compose down --remove-orphans` on the
# stack's own project name before bringing up, so it never touches unrelated
# containers on env-dev.

set -euo pipefail

PROJECT="e2e-xboard-smoke"
COMPOSE_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "$COMPOSE_DIR"

log() { printf '[remote-bootstrap] %s\n' "$*"; }

log "compose dir: $COMPOSE_DIR"

if ! command -v docker >/dev/null 2>&1; then
  log "FATAL: docker not found"
  exit 2
fi

if docker compose version >/dev/null 2>&1; then
  DC="docker compose"
elif command -v docker-compose >/dev/null 2>&1; then
  DC="docker-compose"
else
  log "FATAL: neither 'docker compose' nor 'docker-compose' available"
  exit 2
fi
log "using: $DC"

# Optional registry login (most internal nodes already trust :5000 insecurely).
if [ -n "${E2E_REGISTRY_USER:-}" ] && [ -n "${E2E_REGISTRY_PASS:-}" ]; then
  log "docker login 192.168.3.175:5000 as $E2E_REGISTRY_USER"
  echo "$E2E_REGISTRY_PASS" | docker login 192.168.3.175:5000 \
      -u "$E2E_REGISTRY_USER" --password-stdin
fi

log "pre-pulling upstream base images (best effort)"
docker pull 192.168.3.175:5000/xboard:2.5.4       || true
docker pull 192.168.3.175:5000/xtemplate.v2:1.8.1 || true
docker pull nats:2.10-alpine                       || true
docker pull golang:latest                          || true
docker pull alpine:3.19                            || true

# Build context layout:
#   compose-file -> e2e/deploy/docker-compose.yaml
#   build context roots (e2e/) because Dockerfiles COPY simulators/ and asserter/.
BUILD_CTX="$(cd "$COMPOSE_DIR/.." && pwd)"
log "build context: $BUILD_CTX"

build_img() {
  local img="$1"
  local dockerfile="$2"
  log "docker build -t $img -f $dockerfile ."
  docker build --network=host -t "$img" -f "$dockerfile" "$BUILD_CTX"
}

build_img "e2e-simctl:local"     "$COMPOSE_DIR/Dockerfile.simctl"
build_img "e2e-asserter:local"   "$COMPOSE_DIR/Dockerfile.asserter"
build_img "e2e-netjuggler:local" "$COMPOSE_DIR/Dockerfile.netjuggler"
build_img "xboard-e2e:local"     "$COMPOSE_DIR/Dockerfile.xboard-e2e"

log "bringing compose stack DOWN (if previously up) — project=$PROJECT"
$DC -p "$PROJECT" -f "$COMPOSE_DIR/docker-compose.yaml" down --remove-orphans || true

log "bringing compose stack UP — project=$PROJECT"
$DC -p "$PROJECT" -f "$COMPOSE_DIR/docker-compose.yaml" up -d

# Compose stores `network_mode: service:e2e-xboard` on e2e-netjuggler as a
# static container-id reference at *attach* time. If a subsequent action ever
# recreates xboard (without recreating netjuggler), netjuggler's netns ptr
# goes stale and falls back to its own empty netns (lo only, no eth0), which
# makes iptables-based fault injection silently no-op. Force-rebind here so
# every fresh bootstrap starts clean.
log "rebinding e2e-netjuggler to live xboard netns (defends against compose stale-ptr)"
XBOARD_ID=$(docker inspect -f '{{.Id}}' e2e-xboard 2>/dev/null || true)
if [ -n "$XBOARD_ID" ]; then
  docker rm -f e2e-netjuggler >/dev/null 2>&1 || true
  docker run -d \
    --name e2e-netjuggler \
    --network="container:$XBOARD_ID" \
    --cap-add=NET_ADMIN --cap-add=NET_RAW \
    --restart unless-stopped \
    --entrypoint /sbin/tini \
    e2e-netjuggler:local -- sleep infinity >/dev/null
  sleep 1
  if docker exec e2e-netjuggler ip -br addr 2>/dev/null | grep -q '^eth0'; then
    log "netjuggler successfully bound to xboard netns (eth0 visible)"
  else
    log "WARN: netjuggler rebind did not yield eth0 — network fault injection will no-op"
  fi
fi

log "stack status:"
$DC -p "$PROJECT" -f "$COMPOSE_DIR/docker-compose.yaml" ps

log "waiting up to 90s for xboard HTTP /value (via docker exec into xboard) ..."
ok=0
for i in $(seq 1 30); do
  # xboard API binds to 127.0.0.1:6100 INSIDE the container (hard-coded in
  # api_app.cc:164). Probe from inside via docker exec.
  body="$(docker exec e2e-xboard wget -qO- 'http://127.0.0.1:6100/value?resource_id=e2e_tcp_1' 2>/dev/null || true)"
  if [ -n "$body" ]; then
    log "xboard responded on attempt $i (${#body} bytes)"
    echo "$body" | head -c 512
    echo
    ok=1
    break
  fi
  sleep 3
done

if [ "$ok" != "1" ]; then
  log "WARN: xboard HTTP did not come up in 90s. Dumping last logs:"
  docker logs --tail 200 e2e-xboard || true
  exit 3
fi

log "bootstrap completed OK. Compose project: $PROJECT"
