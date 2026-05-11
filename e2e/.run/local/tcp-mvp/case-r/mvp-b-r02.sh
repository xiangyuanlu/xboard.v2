#!/usr/bin/env bash
# MVP-B-R02 — 复合极端故障下的板间隔离
#
# 对 e2e_tcp_1 同时叠加 3 重灾难：
#   1) iptables DROP (网络分区)
#   2) kill -9 simctl-tcp (对端进程消失，连接不会干净 close)
#   3) 持续 60s
#
# 这是真实野外"设备断电 + 网线脱落"级别的复合故障。验证目标：
#   - e2e_tcp_1:  status 必然 != 1 (已被 F 类验证，此处仅 sanity)
#   - e2e_tcp_2:  **必须** 全程保持 status == 1，且 timestamp 持续
#                 递增 (证明 xboard 没有因邻居板的卡死而阻塞了自己
#                 的采集调度线程)
#
# MVP 阶段只把"status==1 全程"作为强断言；"timestamp 递增"作为
# 观察点记录到 summary (future work)。

set -uo pipefail

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
# shellcheck disable=SC1091
source "$SCRIPT_DIR/../lib.sh"

CASE=mvp-b-r02
BOARD_FAULT=e2e_tcp_1
BOARD_OK=e2e_tcp_2
BASELINE=${BASELINE:-10}
FAULT=${FAULT:-60}
RECOVERY=${RECOVERY:-25}
SLA_RECOVERY_B=${SLA_RECOVERY_B:-10}  # 邻居板不该"恢复"，因为从未故障

case_init "$CASE"

expect_steady_value e2e_tcp_1_1 23
expect_steady_value e2e_tcp_1_2 55
expect_steady_value e2e_tcp_2_1 90
expect_steady_value e2e_tcp_2_2 120

_log "R-02 baseline ${BASELINE}s"
sleep "$BASELINE"

# 1) 网络分区 — xboard 再也无法发 SYN 到 simctl
fault_net_drop "$BOARD_FAULT"
# 2) 同时杀掉对端进程 — 就算后续规则被拿掉，旧连接也不会 FIN
fault_container_kill9 "$BOARD_FAULT"
_log "R-02 fault ${FAULT}s (iptables DROP + kill -9 on $BOARD_FAULT)"
sleep "$FAULT"

# 恢复：先 revert 网络分区，再 start 容器
fault_net_revert "$BOARD_FAULT"
fault_container_start "$BOARD_FAULT"
_log "R-02 recovery ${RECOVERY}s"
sleep "$RECOVERY"

case_end

if ! docker exec e2e-xboard sh -c 'pgrep xboard >/dev/null'; then
  _log "FATAL: xboard crashed under R-02"
  exit 10
fi

run_verify http-collect,nats

# BOARD_OK 必须全程 ==1；不允许任何因为 BOARD_FAULT 抖动而"连坐"的跳变
python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-isolation" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-isolation" \
  --channels http-collect,nats \
  --rids e2e_tcp_2_1,e2e_tcp_2_2 \
  --spec "always=0:$((BASELINE + FAULT + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

# BOARD_FAULT sanity：故障窗口里 status 必然不等于 1
fault_on_rel=$BASELINE
fault_off_rel=$((BASELINE + FAULT))
python3 "$TCPMVP_TOOLS_DIR/status_verdict.py" \
  --case "${CASE}-fault-sanity" \
  --trace "$CASE_TRACE" --intent "$CASE_INTENT" \
  --out-dir "$CASE_REPORTS/${CASE}-fault-sanity" \
  --channels http-collect,nats \
  --rids e2e_tcp_1_1,e2e_tcp_1_2 \
  --spec "fault=$((fault_on_rel + 15)):$((fault_off_rel - 1)) !=1 | recovery=$((fault_off_rel + SLA_RECOVERY_B)):$((fault_off_rel + RECOVERY - 1)) ==1" \
  || CASE_EXIT=$?

archive_case
case_exit
