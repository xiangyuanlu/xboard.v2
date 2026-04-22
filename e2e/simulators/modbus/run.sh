#!/usr/bin/env bash
# Modbus TCP simulator wrapper. See scripts/common.sh for the contract.
set -euo pipefail
DRIVER=modbus
DEFAULT_CTRL_ADDR=":8081"
DEFAULT_CONFIG="$(cd "$(dirname "${BASH_SOURCE[0]}")/../configs" && pwd)/modbus.yaml"
# Defaults match configs/modbus.yaml; override via environment or extra args.
DEFAULT_PLUGIN_FLAGS=(
    --config-file "${MB_CONFIG:-$DEFAULT_CONFIG}"
    --transport "${MB_TRANSPORT:-tcp}"
    --listen    "${MB_LISTEN:-:1502}"
    --slave-id  "${MB_SLAVE_ID:-1}"
)
source "$(dirname "${BASH_SOURCE[0]}")/../scripts/common.sh"
