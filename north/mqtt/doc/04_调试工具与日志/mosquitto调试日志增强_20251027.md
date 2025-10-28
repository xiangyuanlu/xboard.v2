# Mosquitto 调试日志增强 - 定位客户端主动断开原因

**日期**: 2025-10-27 23:00  
**问题**: 抓包显示客户端 (3.100) 主动发送 FIN，需要定位具体原因  
**状态**: ✅ 已添加详细调试日志

---

## 🎯 问题背景

### 用户反馈

> "从抓包上看是，3.100，客户端先发起的FIN，在库里加点日志，定位原因"

### 现有日志的局限性

**已有日志**:
- `mosquitto__reconnect`: 重连时关闭 socket
- `net__socket_close`: socket 关闭操作

**不足**:
- 没有覆盖所有调用 `net__socket_close` 的路径
- 无法确定是哪个代码路径导致的 socket 关闭

---

## 🔧 新增调试日志

### 1. loop.c - 循环错误处理

**位置**: `mosquitto__loop_rc_handle()`

**触发条件**: mosquitto 循环处理时发生错误

**日志内容**:
```
[XBROTHER_DEBUG] mosquitto__loop_rc_handle: Closing socket due to error, rc=%d, sock=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__loop_rc_handle: Socket closed, client_id=%s
```

**关键信息**:
- `rc`: 错误码
- `sock`: socket 文件描述符
- `state`: 连接状态

---

### 2. util_mosq.c - Keepalive 超时

**位置**: `mosquitto__check_keepalive()`

**触发条件**: 
- Bridge 空闲超时
- Keepalive 超时（客户端或服务器端）

**日志内容**:

#### Bridge 空闲超时:
```
[XBROTHER_DEBUG] mosquitto__check_keepalive: Closing socket due to bridge idle timeout, sock=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__check_keepalive: Socket closed (bridge idle), client_id=%s
```

#### Keepalive 超时 (Broker):
```
[XBROTHER_DEBUG] mosquitto__check_keepalive: Closing socket due to keepalive timeout (broker), sock=%d, ping_t=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__check_keepalive: Socket closed (broker keepalive), client_id=%s
```

#### Keepalive 超时 (Client):
```
[XBROTHER_DEBUG] mosquitto__check_keepalive: Closing socket due to keepalive timeout (client), sock=%d, ping_t=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__check_keepalive: Socket closed (client keepalive), client_id=%s
```

**关键信息**:
- `ping_t`: 上次 PING 的时间戳
- `state`: 连接状态

---

### 3. mosquitto.c - 对象销毁

**位置**: `mosquitto_destroy()`

**触发条件**: 销毁 mosquitto 对象时

**日志内容**:
```
[XBROTHER_DEBUG] mosquitto_destroy: Closing socket before destroy, sock=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto_destroy: Socket closed, client_id=%s
```

**关键信息**:
- `sock`: socket 文件描述符
- `state`: 连接状态

---

### 4. connect.c - 客户端主动断开

**位置**: `do_client_disconnect()`

**触发条件**: 
- 应用层调用 `mosquitto_disconnect()`
- 接收到服务器的 DISCONNECT 消息

**日志内容**:
```
[XBROTHER_DEBUG] do_client_disconnect: Closing socket, reason_code=%d, sock=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] do_client_disconnect: Socket closed, client_id=%s
```

**关键信息**:
- `reason_code`: 断开原因码
- `sock`: socket 文件描述符
- `state`: 连接状态

---

### 5. connect.c - 重连时关闭旧连接

**位置**: `mosquitto__reconnect()`

**日志内容** (已有):
```
[XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=%s
```

---

### 6. net_mosq.c - Socket 关闭操作

**位置**: `net__socket_close()`

**日志内容** (已有):
```
[XBROTHER_DEBUG] net__socket_close: About to close socket, sock=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] net__socket_close: Socket closed, rc=%d, client_id=%s
```

---

## 📊 完整的调用链追踪

### 正常重连流程

```
应用层调用 mosquitto_reconnect_async()
  ↓
mosquitto__reconnect()
  ↓
[XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect
  ↓
net__socket_close()
  ↓
[XBROTHER_DEBUG] net__socket_close: About to close socket
  ↓
close(sock) → 发送 FIN
  ↓
[XBROTHER_DEBUG] net__socket_close: Socket closed
  ↓
[XBROTHER_DEBUG] mosquitto__reconnect: Socket closed
```

---

### Keepalive 超时流程

```
mosquitto_loop() → mosquitto__check_keepalive()
  ↓
检测到 keepalive 超时
  ↓
[XBROTHER_DEBUG] mosquitto__check_keepalive: Closing socket due to keepalive timeout
  ↓
net__socket_close()
  ↓
[XBROTHER_DEBUG] net__socket_close: About to close socket
  ↓
close(sock) → 发送 FIN
  ↓
[XBROTHER_DEBUG] net__socket_close: Socket closed
  ↓
[XBROTHER_DEBUG] mosquitto__check_keepalive: Socket closed (client keepalive)
```

---

### 循环错误流程

```
mosquitto_loop() → 发生错误 (rc != 0)
  ↓
mosquitto__loop_rc_handle(rc)
  ↓
[XBROTHER_DEBUG] mosquitto__loop_rc_handle: Closing socket due to error, rc=%d
  ↓
net__socket_close()
  ↓
[XBROTHER_DEBUG] net__socket_close: About to close socket
  ↓
close(sock) → 发送 FIN
  ↓
[XBROTHER_DEBUG] net__socket_close: Socket closed
  ↓
[XBROTHER_DEBUG] mosquitto__loop_rc_handle: Socket closed
```

---

### 应用主动断开流程

```
应用层调用 mosquitto_disconnect()
  ↓
mosquitto_disconnect_v5()
  ↓
send__disconnect() → 发送 MQTT DISCONNECT 消息
  ↓
do_client_disconnect()
  ↓
[XBROTHER_DEBUG] do_client_disconnect: Closing socket, reason_code=%d
  ↓
net__socket_close()
  ↓
[XBROTHER_DEBUG] net__socket_close: About to close socket
  ↓
close(sock) → 发送 FIN
  ↓
[XBROTHER_DEBUG] net__socket_close: Socket closed
  ↓
[XBROTHER_DEBUG] do_client_disconnect: Socket closed
```

---

## 🔍 如何使用这些日志定位问题

### 步骤 1: 查找 FIN 包的时间

从 Wireshark 或 tcpdump 中找到客户端发送 FIN 包的精确时间。

例如: `22:48:59.186`

---

### 步骤 2: 查找对应时间的日志

```bash
grep "22:48:59.186" xboardRun.log -A5 -B5
```

或者直接搜索所有 XBROTHER_DEBUG 日志:

```bash
grep "XBROTHER_DEBUG.*Closing socket" xboardRun.log
```

---

### 步骤 3: 确定调用路径

根据日志中的函数名，确定是哪个代码路径导致的 socket 关闭:

| 函数名 | 原因 | 是否正常 |
|--------|------|----------|
| `mosquitto__reconnect` | 重连时关闭旧连接 | ✅ 正常 |
| `mosquitto__check_keepalive` (client) | Keepalive 超时 | ⚠️ 可能异常 |
| `mosquitto__loop_rc_handle` | 循环错误 | ❌ 异常 |
| `do_client_disconnect` | 应用主动断开 | ✅ 正常（如果是预期的） |
| `mosquitto_destroy` | 销毁对象 | ✅ 正常（如果是退出） |

---

### 步骤 4: 分析原因

#### 如果是 `mosquitto__reconnect`:
- ✅ 正常行为
- 检查为什么需要重连（是否有 OnDisConnect 日志？）

#### 如果是 `mosquitto__check_keepalive`:
- ⚠️ Keepalive 超时
- 检查网络延迟
- 检查 keepalive 配置（当前是 10 秒）
- 检查是否有 PINGREQ/PINGRESP

#### 如果是 `mosquitto__loop_rc_handle`:
- ❌ 循环处理错误
- 检查 `rc` 错误码
- 可能是网络错误、协议错误等

#### 如果是 `do_client_disconnect`:
- 检查 `reason_code`
- 检查应用层是否调用了 `mosquitto_disconnect()`
- 检查是否收到服务器的 DISCONNECT 消息

---

## 📝 预期日志输出

### 正常的重连流程

```
[22:48:59.178] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=16, client_id=xxx
[22:48:59.178] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: About to close socket, sock=16, state=3, client_id=xxx
[22:48:59.178] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: Socket closed, rc=0, client_id=xxx
[22:48:59.178] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=xxx
```

---

### Keepalive 超时

```
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__check_keepalive: Closing socket due to keepalive timeout (client), sock=256, ping_t=1698425339, state=3, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: About to close socket, sock=256, state=3, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: Socket closed, rc=0, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__check_keepalive: Socket closed (client keepalive), client_id=xxx
```

---

### 循环错误

```
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__loop_rc_handle: Closing socket due to error, rc=7, sock=256, state=3, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: About to close socket, sock=256, state=3, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] net__socket_close: Socket closed, rc=0, client_id=xxx
[22:48:59.186] [MOSQUITTO_LOG] [XBROTHER_DEBUG] mosquitto__loop_rc_handle: Socket closed, client_id=xxx
```

---

## 🎯 总结

### ✅ 已完成

1. **在 5 个关键位置添加了调试日志**:
   - `mosquitto__loop_rc_handle` (循环错误)
   - `mosquitto__check_keepalive` (keepalive 超时)
   - `mosquitto_destroy` (对象销毁)
   - `do_client_disconnect` (主动断开)
   - `mosquitto__reconnect` (重连，已有)

2. **日志包含关键信息**:
   - 函数名（明确调用路径）
   - socket 文件描述符
   - 连接状态
   - 错误码/原因码
   - 客户端 ID

3. **覆盖所有 `net__socket_close` 调用路径**

---

### 📝 下一步

1. **重新编译** (必须 clean):
   ```bash
   cd /home/xbrother/project-new/au02/xboard.v2/build_local
   make clean
   make mqtt_northor -j$(nproc)
   ```

2. **部署并测试**

3. **查看日志**:
   ```bash
   grep "XBROTHER_DEBUG.*Closing socket" xboardRun.log
   ```

4. **对比抓包时间**:
   - 找到 FIN 包的时间
   - 在日志中查找对应时间
   - 确定调用路径

---

**修改人员**: AI Assistant  
**最后更新**: 2025-10-27 23:00  
**状态**: ✅ 日志已添加，等待编译测试  
**修改文件**: 
- `lib/loop.c`
- `lib/util_mosq.c`
- `lib/mosquitto.c`
- `lib/connect.c`

