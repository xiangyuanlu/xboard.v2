# compose-expand 完成记录（2026-04-21）

## 变更清单

| 文件 | 变更 | 目的 |
|---|---|---|
| `deploy/docker-compose.yaml` | 新增 `e2e-simctl-tcp-2`（静态 IP `172.31.77.11`，`tcp-b.sim.json`）；新增 `e2e-netjuggler`（共享 xboard netns，`cap_add: [NET_ADMIN, NET_RAW]`）；`e2e-xboard.depends_on` 加 `e2e-simctl-tcp-2`；`e2e-asserter.command` 的 `--case=modbus-tcp-mvp` / `--http-rid=e2e_tcp_1,e2e_tcp_2` | 双板 + 网络故障注入能力 |
| `deploy/Dockerfile.netjuggler` | `alpine:3.19 + iptables/tc/socat/tcpdump/dig/curl` | 不污染 xboard 镜像，把测试工具单独封装成 sidecar |
| `deploy/configs/resources.json` | 新增 board `e2e_tcp_2`（`172.31.77.11:5020`） | 支持 R02 不连坐 |
| `deploy/sims/tcp-b.sim.json` | `TEMP=900, HUMI=1200`（缩放后 `90/120`），与 tcp.sim.json 的 `230/550 → 23/55` 做区分 | 让 trace 能分辨两块板 |
| `deploy/scripts/remote-bootstrap.sh` | 增加 `e2e-netjuggler:local` 的构建步 | 一键部署 |

## 决策记录

- **放弃 plan 原文的"xboard 容器加 cap_add + 装 iptables"**。xboard 基础镜像是 busybox-glibc，没 apk，在其内部装 iptables 既污染被测镜像又要引入静态二进制。最终选 sidecar 方案：`nicolaka/netshoot` 思路，但用本地自建 `e2e-netjuggler:local`（基于 alpine:3.19），避免对 docker.io 的外网依赖。
- **RTU 本轮继续延后**。netjuggler 已经预装 socat，复活 RTU 的主要阻塞已消除，但 compose-expand 范围不含。

## netjuggler 冒烟实测（`tmp_probe_iptables.sh` 产出）

> 目的：验证 netjuggler 共享 xboard netns 后，iptables OUTPUT DROP 能精确打断 xboard → simctl-tcp 的流量，且不连坐 xboard → simctl-tcp-2（这就是 MVP-B-F05 + MVP-B-R02 的最小闭环）。

```
=== T0 baseline ===
[baseline] rid=e2e_tcp_1  statuses="status":1|"status":1
[baseline] rid=e2e_tcp_2  statuses="status":1|"status":1

=== T1 inject (iptables -A OUTPUT -d 172.31.77.10 -p tcp --dport 5020 -j DROP) ===
-A OUTPUT -d 172.31.77.10/32 -p tcp -m tcp --dport 5020 -j DROP

=== T2 wait 45s then resample ===
[after-15s] rid=e2e_tcp_1  statuses="status":0|"status":0
[after-15s] rid=e2e_tcp_2  statuses="status":1|"status":1
[after-30s] rid=e2e_tcp_1  statuses="status":0|"status":0
[after-30s] rid=e2e_tcp_2  statuses="status":1|"status":1
[after-45s] rid=e2e_tcp_1  statuses="status":0|"status":0
[after-45s] rid=e2e_tcp_2  statuses="status":1|"status":1

=== T3 revert (iptables -D OUTPUT ...) ===
-P OUTPUT ACCEPT

=== T4 recovery (wait 20s) ===
[recovered] rid=e2e_tcp_1  statuses="status":1|"status":1
[recovered] rid=e2e_tcp_2  statuses="status":1|"status":1
```

### 结论与对 MVP 判据的反哺

1. **F05 故障感知 SLA**：在 T1 注入后**首个 15s 采样点**就已翻到故障（`1 → 0`）；考虑到 `limit_interval=1000ms` + `timeout=3000ms` + 3 次重试，下界基本在 10s 内。`<SLA_FAULT_SEC>` 的**占位值可以从 15s 起手**，后续拿 trace 更精细地推（`backfill-sla` TODO）。
2. **R01/R02 恢复 SLA**：revert 后 **20s 内自愈**回到 `status=1`，并未出现 F04 里担心的"线程永久消失"。
3. **关键 oracle 修正**：xboard 对"TCP SYN 被 DROP"（网络层 half-open / 一直无响应）的 status 是 `0`，**不是** 255。这和 `collect_app.cc:1634` 的 `status is 255` 日志场景不同（那是 board 未载入 / 完全挂起）。
   - ⇒ `status-verdict.py` 在工具阶段要把 **健康判据定为 `status == 1`**，**故障判据定为 `status ∈ {0, 255}`**（或者更通用：`status != 1`）。
4. **不连坐**：整个 45s 故障窗口内，`e2e_tcp_2` 两点位 status 始终 `1|1`，印证了 R02 的期望。R02 用例可以直接按"F05 打 1 号板，同时断言 2 号板窗口内全程 status=1" 落地。

## 后续依赖

- `asserter-flag`：下一个 TODO，给 asserter `verify` 加 `--require-channels`，让 L1 可达性只对显式声明的通道（如 `http-collect,nats`）判定，避免 `/value` 缓存没注册时误报。
- `lib.sh`：把上面的 `docker exec e2e-netjuggler iptables -A/-D …` 抽成 `fault_net_drop` / `fault_net_revert` 函数。
- `case-f` 里的 `mvp-b-f05` 几乎就是本 probe 脚本的封装版。
