#!/usr/bin/env bash
# Santak UPS (MEGA-tec compatible) simulator wrapper.
set -euo pipefail
DRIVER=santak
DEFAULT_CTRL_ADDR=":8083"
DEFAULT_CONFIG="$(cd "$(dirname "${BASH_SOURCE[0]}")/../configs" && pwd)/santak.yaml"
DEFAULT_PLUGIN_FLAGS=(
    --transport "${SANTAK_TRANSPORT:-tcp}"
    --listen    "${SANTAK_LISTEN:-:2500}"
)
# Default YAML command set (see configs/santak.yaml). CLI/env remains the
# override layer; SANTAK_CONFIG can point at an alternate command profile.
if [[ -n "${SANTAK_CONFIG:-$DEFAULT_CONFIG}" ]]; then
    DEFAULT_PLUGIN_FLAGS+=( --config "${SANTAK_CONFIG:-$DEFAULT_CONFIG}" )
fi
source "$(dirname "${BASH_SOURCE[0]}")/../scripts/common.sh"
