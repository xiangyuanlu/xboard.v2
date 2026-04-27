#!/usr/bin/env bash
# MVP-B-J02 — 链路延迟 + 抖动，验证 xboard 的读超时容忍度
#
# Inject delay_ms=500 + jitter_ms=200 到 e2e_tcp_1 的 simctl，持续 60s。
# simctl 的响应时间服从 ~Normal(500, 200) ms，99.7 % 落在 [0, 1100] ms
# 之内；xboard 的读超时默认 3000 ms（resources.json 里的 timeout=3000），
# 所以单次读取的超时概率远小于 0.1 %，status 应稳定在 ==1。
#
# 这是"链路健康但延迟加剧"的真实场景：Wi-Fi 弱信号、跨机房链路抖动、
# 交换机 QoS 拥塞等。xboard 不应因此误报设备离线。
#
# Oracle:
#   - e2e_tcp_1:  全程 ==1 (含压测期 & 恢复期)
#   - e2e_tcp_2:  全程 ==1 (不连坐)

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-j02
BOARD_FAULT=e2e_tcp_1
BASELINE=${BASELINE:-10}
STRESS=${STRESS:-60}
RECOVERY=${RECOVERY:-15}

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "J-02 baseline ${BASELINE}s"
sleep "$BASELINE"

fault_simctl_inject "$BOARD_FAULT" '{"delay_ms":500,"jitter_ms":200}'
_log "J-02 stress ${STRESS}s (delay=500ms jitter=200ms on $BOARD_FAULT)"
sleep "$STRESS"

fault_simctl_revert "$BOARD_FAULT"
_log "J-02 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under J-02"
  exit 10
fi

run_verify http-collect,nats

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusA" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusA" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "all=0:$((BASELINE + STRESS + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-statusB" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-statusB" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "steady=0:$((BASELINE + STRESS + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

archive_case
case_exit
