#!/usr/bin/env bash
# SNMP v2c agent wrapper.
set -euo pipefail
DRIVER=snmp
DEFAULT_CTRL_ADDR=":8082"
DEFAULT_CONFIG="$(cd "$(dirname "${BASH_SOURCE[0]}")/../configs" && pwd)/snmp.yaml"
DEFAULT_PLUGIN_FLAGS=(
    --config-file     "${SNMP_CONFIG:-$DEFAULT_CONFIG}"
    --listen          "${SNMP_LISTEN:-127.0.0.1:1161}"
    --read-community  "${SNMP_READ_COMMUNITY:-${SNMP_COMMUNITY:-public}}"
    --write-community "${SNMP_WRITE_COMMUNITY:-${SNMP_COMMUNITY:-public}}"
    --trap-target     "${SNMP_TRAP_TARGET:-127.0.0.1:1162}"
)
source "$(dirname "${BASH_SOURCE[0]}")/../scripts/common.sh"
