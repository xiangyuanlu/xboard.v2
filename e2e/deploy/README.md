# e2e/deploy — Modbus TCP + RTU 一键栈

此目录承载一次性 / 手动触发的 E2E 部署栈，目的只有一件事：

> 用远端（或本地）docker 起一套 **xboard + NATS + simctl(TCP/RTU)** 最小闭环，
> 然后通过 HTTP `/value` 和 NATS `value` 主题验证 Modbus 采集链路是否工作。

> 架构设计见 `e2e/E2E-MVP落地执行说明书.md`。这里只解释如何跑。

## 栈组成

```
  ┌───────────────────── e2e-net (bridge) ─────────────────────┐
  │                                                            │
  │  e2e-nats (nats:2.12.5, :4222)                             │
  │                                                            │
  │  e2e-simctl-tcp (Modbus TCP, :5020)                        │
  │                                                            │
  │  e2e-xboard                                                │
  │   ├── /opt/app/bin/xboard.v2  (xboard:2.5.4 基础镜像)     │
  │   ├── 北向 nats → e2e-nats:4222 (subject=value)           │
  │   ├── HTTP /value on :6100                                 │
  │   └── (可选) 容器内 socat + simctl-rtu 做 RTU                │
  └────────────────────────────────────────────────────────────┘
```

## 关键决策摘要

| 项 | 选择 | 理由 |
|---|---|---|
| resource.mode | `json` | 绕开 xboardmanagement / xcmdb 依赖，直接读 `resources.json` |
| 点表 xlsx | 复用 `xtemplate.v2:1.8.1` 镜像里 `2_5_14_1_1_1_2.xlsx`（温湿度） | 用真实 Modbus 点表结构，避免自制 xlsx 踩坑 |
| 北向 | 只启 `libnats_northor.so` | 任务只要 NATS；其他插件 `norths.json` 不声明即不加载 |
| HTTP /value | 把 `api.json` 的 ip 从 `127.0.0.1` 改为 `0.0.0.0` | 容器外可 curl |
| RTU | `socat` + `simctl --transport rtu` 与 xboard **同容器** | pty 跨不过 mount namespace |

## 执行顺序

```bash
# 在能 SSH 到 docker host 的机器上：
cd e2e/deploy
./scripts/remote-bootstrap.sh         # 构建镜像 + up -d + tail logs 确认起来
./scripts/smoke-modbus-tcp.sh         # 冒烟：simctl 写值 → 对 HTTP/NATS 验证
./scripts/smoke-modbus-rtu.sh         # 冒烟：同上，走 RTU
./scripts/teardown.sh                 # 清栈（只删 e2e-* 容器/网络）
```

所有脚本只会创建/销毁 **`e2e-*`** 前缀的资源。Host 上的其他容器一律不触碰。
