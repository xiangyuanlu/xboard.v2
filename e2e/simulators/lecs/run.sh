#!/usr/bin/env bash
# LECS simulator wrapper.
set -euo pipefail
DRIVER=lecs
DEFAULT_CTRL_ADDR=":8084"
DEFAULT_CONFIG="$(cd "$(dirname "${BASH_SOURCE[0]}")/../configs" && pwd)/lecs.yaml"
DEFAULT_PLUGIN_FLAGS=(
    --config-file "${LECS_CONFIG:-$DEFAULT_CONFIG}"
    --transport   "${LECS_TRANSPORT:-tcp}"
    --listen      "${LECS_LISTEN:-:7000}"
    --ver         "${LECS_VER:-33}"            # 0x21 decimal
    --addr        "${LECS_ADDR:-1}"
    --point-bytes "${LECS_POINT_BYTES:-2}"
)
source "$(dirname "${BASH_SOURCE[0]}")/../scripts/common.sh"
