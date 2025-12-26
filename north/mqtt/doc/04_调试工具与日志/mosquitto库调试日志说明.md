# Mosquitto 库调试日志说明

**日期**: 2025-10-27 22:40  
**目的**: 追踪为什么客户端主动断开连接  
**状态**: ✅ 已添加调试日志

---

## 🎯 问题

**用户反馈**: "我自己看的截图，还是，3.100主动断开的"

**需要确认**:
- 是 `mosquitto_reconnect_async` 内部主动关闭的？
- 还是其他原因导致的？

---

## 🔧 添加的调试日志

### 位置 1: `mosquitto__reconnect` 函数

**文件**: `xboard.v2/third_party/mosquitto-2.0.14/lib/connect.c`  
**行号**: 194-201

**添加的日志**:
```c
if(mosq->sock != INVALID_SOCKET){
    // ========== DEBUG LOG: mosquitto_reconnect_async 会先关闭现有连接 ==========
    log__printf(mosq, MOSQ_LOG_INFO, "[XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=%d, client_id=%s", 
                mosq->sock, mosq->id ? mosq->id : "NULL");
    net__socket_close(mosq);
    log__printf(mosq, MOSQ_LOG_INFO, "[XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=%s", 
                mosq->id ? mosq->id : "NULL");
}
```

**说明**:
- 这个日志会在 `mosquitto_reconnect_async` 调用时触发
- 如果有现有连接（`sock != INVALID_SOCKET`），会先关闭它
- 然后再建立新连接

### 位置 2: `net__socket_close` 函数

**文件**: `xboard.v2/third_party/mosquitto-2.0.14/lib/net_mosq.c`  
**行号**: 238-252

**添加的日志**:
```c
if(mosq->sock != INVALID_SOCKET){
    // ========== DEBUG LOG: 实际关闭 socket ==========
    log__printf(mosq, MOSQ_LOG_INFO, "[XBROTHER_DEBUG] net__socket_close: About to close socket, sock=%d, state=%d, client_id=%s", 
                mosq->sock, mosq->state, mosq->id ? mosq->id : "NULL");
    // ... 关闭 socket ...
    rc = COMPAT_CLOSE(mosq->sock);
    log__printf(mosq, MOSQ_LOG_INFO, "[XBROTHER_DEBUG] net__socket_close: Socket closed, rc=%d, client_id=%s", 
                rc, mosq->id ? mosq->id : "NULL");
    mosq->sock = INVALID_SOCKET;
}
```

**说明**:
- 这个日志会在实际关闭 socket 时触发
- 记录关闭前的 socket 描述符和状态
- 记录关闭操作的返回值

---

## 📊 预期的日志输出

### 正常的 `mosquitto_reconnect_async` 流程

```
[应用层] OnMessage [STEP3] Reconnecting with new credentials (no explicit disconnect)
         ↓
[mosquitto] [XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=X, client_id=xxx
         ↓
[mosquitto] [XBROTHER_DEBUG] net__socket_close: About to close socket, sock=X, state=Y, client_id=xxx
         ↓
[mosquitto] [XBROTHER_DEBUG] net__socket_close: Socket closed, rc=0, client_id=xxx
         ↓
[mosquitto] [XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=xxx
         ↓
[mosquitto] 建立新连接...
         ↓
[应用层] OnConnect: 新连接成功
```

### 如果是其他原因导致的断开

如果看不到 `[XBROTHER_DEBUG] mosquitto__reconnect` 日志，说明不是 `mosquitto_reconnect_async` 导致的。

---

## 🔍 如何使用这些日志

### 步骤 1: 重新编译

```bash
cd /home/xbrother/project-new/au02/xboard.v2/build_local
make clean
make mqtt_northor -j$(nproc)
```

**重要**: 必须 `make clean`，因为修改了 mosquitto 库的源代码。

### 步骤 2: 部署并测试

```bash
# 复制到目标机器
# 重启 xboard 服务
```

### 步骤 3: 查看日志

```bash
grep "XBROTHER_DEBUG" xboardRun.log
```

**预期输出**:
```
[时间] [I] [XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=X, client_id=xxx
[时间] [I] [XBROTHER_DEBUG] net__socket_close: About to close socket, sock=X, state=Y, client_id=xxx
[时间] [I] [XBROTHER_DEBUG] net__socket_close: Socket closed, rc=0, client_id=xxx
[时间] [I] [XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=xxx
```

### 步骤 4: 分析结果

#### 情况 A: 看到 `mosquitto__reconnect` 日志

**说明**: 
- 断开是 `mosquitto_reconnect_async` 导致的
- 这是正常行为
- mosquitto 库在重连时会先关闭旧连接

**时间线**:
```
应用层调用 mosquitto_reconnect_async
  ↓
mosquitto 关闭旧连接 (发送 FIN)
  ↓
OnDisConnect 被触发
  ↓
mosquitto 建立新连接
  ↓
OnConnect 被触发
```

**结论**: 
- 不是代码 Bug
- 是 mosquitto 库的正常行为
- 无需修改客户端代码

#### 情况 B: 没有看到 `mosquitto__reconnect` 日志

**说明**:
- 断开不是 `mosquitto_reconnect_async` 导致的
- 可能是其他原因：
  1. 服务器主动断开
  2. 网络错误
  3. 其他代码调用了 `mosquitto_disconnect`

**需要进一步调查**:
- 查看 OnDisConnect 的 reason_code
- 查看抓包文件
- 查找其他可能调用 disconnect 的地方

---

## 📝 日志字段说明

### `sock`

**含义**: Socket 文件描述符

**示例**: `sock=5`

**说明**: 
- 每个 TCP 连接都有一个唯一的 socket 描述符
- 如果看到 `sock` 值变化，说明建立了新连接

### `state`

**含义**: Mosquitto 连接状态

**可能的值**:
- `mosq_cs_new` (0): 新建
- `mosq_cs_connected` (1): 已连接
- `mosq_cs_disconnecting` (2): 正在断开
- `mosq_cs_connect_async` (3): 异步连接中
- `mosq_cs_connect_pending` (4): 连接挂起
- `mosq_cs_connect_srv` (5): SRV 查询中
- `mosq_cs_disconnect_ws` (6): WebSocket 断开
- `mosq_cs_disconnected` (7): 已断开
- `mosq_cs_socks5_new` (8): SOCKS5 新建
- ...

**说明**:
- 正常的重连流程中，state 应该是 `mosq_cs_connected` (1)
- 如果 state 是其他值，可能有问题

### `rc`

**含义**: 返回值

**可能的值**:
- `0`: 成功
- `-1`: 失败

**说明**:
- `rc=0` 说明 socket 关闭成功
- `rc=-1` 说明关闭失败（但这通常不影响功能）

### `client_id`

**含义**: MQTT 客户端 ID

**示例**: `client_id=d1247c58101153616c14689868e8f559`

**说明**:
- 用于区分不同的客户端
- 方便在日志中追踪特定客户端的行为

---

## 🎯 预期结论

### 如果看到 mosquitto__reconnect 日志

**结论**: 
> **客户端主动断开是因为 `mosquitto_reconnect_async` 内部行为**
> 
> 这是 mosquitto 库的正常设计，不是 Bug。

**原因**:
1. `mosquitto_reconnect_async` 被调用
2. 检测到有现有连接 (`sock != INVALID_SOCKET`)
3. 先关闭旧连接（发送 FIN）
4. 再建立新连接

**为什么要这样设计？**
- 确保使用新的认证信息（username/password）
- 避免连接状态混乱
- 符合 MQTT 协议规范

**客户端代码是否需要修改？**
- ❌ 不需要
- 这是 mosquitto 库的内部实现
- 客户端代码无法控制

**用户看到的 "客户端主动断开" 是正常的吗？**
- ✅ 是的
- 这是为了用新的 token 重连
- 不是代码 Bug

---

## 📊 与 Wireshark 抓包的对应关系

### Wireshark 中看到的

```
时间 T+0ms:  PUBLISH (历史数据)
时间 T+1ms:  应用层调用 mosquitto_reconnect_async
时间 T+2ms:  FIN 包 (客户端 → 服务器) ← 这个 FIN
时间 T+3ms:  OnDisConnect 触发
时间 T+5ms:  CONNECT (新连接)
时间 T+6ms:  OnConnect 触发
```

### 日志中看到的

```
T+0ms  OnMessage [STEP3] Reconnecting...
T+1ms  [XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket...
T+1ms  [XBROTHER_DEBUG] net__socket_close: About to close socket...
T+1ms  [XBROTHER_DEBUG] net__socket_close: Socket closed...
T+2ms  [XBROTHER_DEBUG] mosquitto__reconnect: Socket closed...
T+3ms  OnDisConnect
T+5ms  OnConnect
```

**对应关系**:
- Wireshark 中的 FIN 包 = `net__socket_close` 中的 `COMPAT_CLOSE`
- 这个 FIN 是 `mosquitto_reconnect_async` 主动发送的
- 不是服务器拒绝或其他错误导致的

---

## 🔧 编译和部署

### 完整的编译命令

```bash
cd /home/xbrother/project-new/au02/xboard.v2/build_local

# 清理旧的编译文件（重要！）
make clean

# 重新编译 MQTT 插件
make mqtt_northor -j$(nproc)

# 检查编译结果
ls -lh output/mqtt_northor/libmqtt_northor.so

# 检查日志字符串是否编译进去
strings output/mqtt_northor/libmqtt_northor.so | grep "XBROTHER_DEBUG"
```

**预期输出**:
```
[XBROTHER_DEBUG] mosquitto__reconnect: Closing existing socket before reconnect, sock=%d, client_id=%s
[XBROTHER_DEBUG] mosquitto__reconnect: Socket closed, client_id=%s
[XBROTHER_DEBUG] net__socket_close: About to close socket, sock=%d, state=%d, client_id=%s
[XBROTHER_DEBUG] net__socket_close: Socket closed, rc=%d, client_id=%s
```

如果看到这些字符串，说明编译成功。

---

**分析人员**: AI Assistant  
**最后更新**: 2025-10-27 22:40  
**状态**: ✅ 调试日志已添加，等待编译测试  
**优先级**: P0 (最高)  
**下一步**: 重新编译并测试

