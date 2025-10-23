# JetLinks MQTT 设备接入规范文档

## 目录

1. [协议版本信息](#1-协议版本信息)
2. [认证机制](#2-认证机制)
3. [Topic 规范与消息格式](#3-topic-规范与消息格式)
   - 3.1 [下行Topic（平台→设备）](#31-下行topic平台设备)
     - 3.1.1 [采集器设备命令](#311-采集器设备命令)
     - 3.1.2 [子设备命令](#312-子设备命令)
   - 3.2 [上行Topic（设备→平台）](#32-上行topic设备平台)
     - 3.2.1 [采集器设备消息](#321-采集器设备消息)
     - 3.2.2 [子设备消息](#322-子设备消息)
   - 3.3 [消息格式](#33-消息格式)
     - 3.3.1 [采集器设备消息格式](#331-采集器设备消息格式)
     - 3.3.2 [子设备消息格式](#332-子设备消息格式)
4. [JetLinks 网关配置](#4-jetlinks-网关配置)
5. [采集器接入规范](#5-采集器接入规范)
6. [注意事项](#6-注意事项)
7. [版本兼容性](#7-版本兼容性)
8. [设备上报规范](#8-设备上报规范)

---

## 1. 协议版本信息

- **JetLinks版本**: 1.10.0-SNAPSHOT
- **协议包版本**: jetlinks-official-protocol 2.0-SNAPSHOT
- **协议名称**: JetLinks MQTT
- **传输协议**: MQTT 3.1.1

## 2. 认证机制

### 2.1 认证格式
- **用户名**: `secureId|timestamp`
- **密码**: `md5(secureId|timestamp|secureKey)`
- **时间戳**: 当前时间戳（毫秒）
- **时间容差**: ±5分钟

### 2.2 JetLinks配置
在JetLinks平台中，只需要配置：
- **secureId**: 安全ID
- **secureKey**: 安全密钥

### 2.3 认证示例
```python
import hashlib
import time

secure_id = "jetlinks"      # 在JetLinks中配置的secureId
secure_key = "jetlinks"     # 在JetLinks中配置的secureKey
timestamp = str(int(time.time() * 1000))

username = f"{secure_id}|{timestamp}"
password = hashlib.md5(f"{secure_id}|{timestamp}|{secure_key}".encode('utf-8')).hexdigest()
```

## 3. Topic 规范与消息格式

### 3.1 下行Topic（平台→设备）

#### 3.1.1 采集器设备命令

| Topic | 说明 | 使用场景 | 是否必须实现 |
|-------|------|----------|-------------|
| `/{productId}/{deviceId}/properties/read` | 读取采集器属性 | 平台主动读取采集器设备属性值 | **必须** |
| `/{productId}/{deviceId}/properties/write` | 修改采集器属性 | 平台修改采集器设备属性值 | 可选 |
| `/{productId}/{deviceId}/function/invoke` | 调用采集器功能 | 平台调用采集器设备功能（如启用/禁用） | 可选 |
| `/{productId}/{deviceId}/disconnect` | 断开采集器连接 | 平台主动断开采集器设备连接 | 可选 |
| `/{productId}/{deviceId}/state-check` | 检查采集器状态 | 平台检查采集器设备状态 | **必须** |

#### 3.1.2 子设备命令

| Topic | 说明 | 使用场景 | 是否必须实现 |
|-------|------|----------|-------------|
| `/{productId}/{deviceId}/child/{childDeviceId}/properties/read` | 读取子设备属性 | 平台通过采集器读取子设备属性值 | **必须** |
| `/{productId}/{deviceId}/child/{childDeviceId}/properties/write` | 修改子设备属性 | 平台通过采集器修改子设备属性值 | 可选 |
| `/{productId}/{deviceId}/child/{childDeviceId}/function/invoke` | 调用子设备功能 | 平台通过采集器调用子设备功能 | 可选 |

### 3.2 上行Topic（设备→平台）

#### 3.2.1 采集器设备消息

| Topic | 说明 | 使用场景 | 是否必须实现 |
|-------|------|----------|-------------|
| `/{productId}/{deviceId}/online` | 采集器上线 | 采集器设备连接时上报在线状态 | **必须** |
| `/{productId}/{deviceId}/offline` | 采集器离线 | 采集器设备断开时上报离线状态 | **必须** |
| `/{productId}/{deviceId}/properties/report` | 采集器属性上报 | 采集器定期上报自身属性数据 | **必须** |
| `/{productId}/{deviceId}/properties/read/reply` | 采集器属性读取回复 | 采集器回复属性读取命令 | **必须** |
| `/{productId}/{deviceId}/state-check/reply` | 采集器状态检查回复 | 采集器回复状态检查命令 | **必须** |
| `/{productId}/{deviceId}/event/{eventId}` | 采集器事件上报 | 采集器上报自身事件（如心跳、告警） | 可选 |
| `/{productId}/{deviceId}/tags` | 采集器标签更新 | 采集器更新自身标签信息 | 可选 |
| `/{productId}/{deviceId}/register` | 采集器注册 | 采集器首次连接时注册设备信息 | 可选 |
| `/{productId}/{deviceId}/unregister` | 采集器注销 | 采集器注销设备信息 | 可选 |
| `/{productId}/{deviceId}/log` | 采集器日志上报 | 采集器上报运行日志 | 可选 |

#### 3.2.2 子设备消息

| Topic | 说明 | 使用场景 | 是否必须实现 |
|-------|------|----------|-------------|
| `/{productId}/{deviceId}/child/{childDeviceId}/connected` | 子设备连接 | 子设备建立连接时上报 | **必须** |
| `/{productId}/{deviceId}/child/{childDeviceId}/disconnect` | 子设备断开 | 子设备断开连接时上报 | **必须** |
| `/{productId}/{deviceId}/child/{childDeviceId}/properties/report` | 子设备属性上报 | 子设备定期上报属性数据 | **必须** |
| `/{productId}/{deviceId}/child/{childDeviceId}/properties/read/reply` | 子设备属性读取回复 | 子设备回复属性读取命令 | **必须** |
| `/{productId}/{deviceId}/child/{childDeviceId}/properties/write/reply` | 子设备属性修改回复 | 子设备回复属性修改命令 | 可选 |
| `/{productId}/{deviceId}/child/{childDeviceId}/function/invoke/reply` | 子设备功能调用回复 | 子设备回复功能调用命令 | 可选 |
| `/{productId}/{deviceId}/child/{childDeviceId}/disconnect/reply` | 子设备断开连接回复 | 子设备回复断开连接命令 | 可选 |
| `/{productId}/{deviceId}/child/{childDeviceId}/event/{eventId}` | 子设备事件上报 | 子设备上报事件（如告警、状态变化） | 可选 |

### 3.3 消息格式

#### 3.3.1 采集器设备消息格式

**1. 采集器状态消息**

**上线消息** - `/{productId}/{deviceId}/online`
```json
{
  "deviceId": "jetlinks002",
  "timestamp": 1640995200000
}
```

**离线消息** - `/{productId}/{deviceId}/offline`
```json
{
  "deviceId": "jetlinks002",
  "timestamp": 1640995200000
}
```

**2. 采集器属性消息**

**属性上报** - `/{productId}/{deviceId}/properties/report`
```json
{
  "messageId": "uuid",
  "timestamp": 1640995200000,
  "properties": {
    "cjq001": 100
  }
}
```

**属性读取回复** - `/{productId}/{deviceId}/properties/read/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "properties": {
    "cjq001": 100
  },
  "timestamp": 1640995200000
}
```

**属性修改回复** - `/{productId}/{deviceId}/properties/write/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "timestamp": 1640995200000
}
```

**3. 采集器功能消息**

**功能调用回复** - `/{productId}/{deviceId}/function/invoke/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "output": {
    "status": true
  },
  "timestamp": 1640995200000
}
```

**4. 采集器其他消息**

**事件上报** - `/{productId}/{deviceId}/event/{eventId}`
```json
{
  "eventId": "heartbeat",
  "data": {
    "uptime": 3600,
    "deviceCount": 5
  },
  "timestamp": 1640995200000
}
```

**标签更新** - `/{productId}/{deviceId}/tags`
```json
{
  "tags": {
    "location": "机房A",
    "version": "v1.0.0",
    "status": "running"
  },
  "timestamp": 1640995200000
}
```

**断开连接回复** - `/{productId}/{deviceId}/disconnect/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "timestamp": 1640995200000
}
```

**状态检查回复** - `/{productId}/{deviceId}/state-check/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "timestamp": 1640995200000
}
```

#### 3.3.2 子设备消息格式

**1. 子设备状态消息**

**连接消息** - `/{productId}/{deviceId}/child/{childDeviceId}/connected`
```json
{
  "deviceId": "jetlinks_sb_01",
  "timestamp": 1640995200000
}
```

**断开消息** - `/{productId}/{deviceId}/child/{childDeviceId}/disconnect`
```json
{
  "deviceId": "jetlinks_sb_01",
  "timestamp": 1640995200000
}
```

**2. 子设备属性消息**

**属性上报** - `/{productId}/{deviceId}/child/{childDeviceId}/properties/report`
```json
{
  "messageId": "uuid",
  "timestamp": 1640995200000,
  "properties": {
    "th0001": 25.5,
    "th0002": 60.2
  }
}
```

**属性读取回复** - `/{productId}/{deviceId}/child/{childDeviceId}/properties/read/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "properties": {
    "th0001": 25.5,
    "th0002": 60.2
  },
  "timestamp": 1640995200000
}
```

**属性修改回复** - `/{productId}/{deviceId}/child/{childDeviceId}/properties/write/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "timestamp": 1640995200000
}
```

**3. 子设备功能消息**

**功能调用回复** - `/{productId}/{deviceId}/child/{childDeviceId}/function/invoke/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "output": {
    "result": "success"
  },
  "timestamp": 1640995200000
}
```

**4. 子设备其他消息**

**事件上报** - `/{productId}/{deviceId}/child/{childDeviceId}/event/{eventId}`
```json
{
  "eventId": "alarm",
  "data": {
    "level": "high",
    "message": "温度过高"
  },
  "timestamp": 1640995200000
}
```

**断开连接回复** - `/{productId}/{deviceId}/child/{childDeviceId}/disconnect/reply`
```json
{
  "messageId": "uuid",
  "success": true,
  "timestamp": 1640995200000
}
```

## 4. JetLinks 网关配置

### 4.1 网络组件配置
- **类型**: MQTT客户端
- **主机**: MQTT Broker地址
- **端口**: 1883
- **客户端ID**: 唯一标识
- **用户名**: 可选（匿名连接）
- **密码**: 可选（匿名连接）

### 4.2 设备网关配置
- **网关ID**: 唯一标识
- **网络组件**: 选择上述MQTT客户端
- **协议**: JetLinks MQTT
- **产品ID**: 设备产品ID
- **认证配置**: secureId, secureKey

### 4.3 Topic配置（推荐）
```
上行Topic: /{productId}/{deviceId}/#
下行Topic: /{productId}/{deviceId}/#
```

## 5. 采集器接入规范

### 5.1 采集器架构
采集器作为网关设备，管理多个子设备（采集设备）：
- **采集器**: 网关设备，负责与JetLinks平台通信
- **子设备**: 采集设备，由采集器管理，不直接与平台通信

### 5.2 采集器必须完成的动作

#### 5.2.1 连接和认证
1. **连接MQTT Broker**
   - 使用JetLinks认证方式连接
   - 客户端ID使用采集器ID

2. **订阅下行命令Topic**
   ```
   /{productId}/{collectorId}/#                    # 采集器命令
   /{productId}/{collectorId}/child/+/#            # 子设备命令
   ```

#### 5.2.2 设备状态上报（必须）
1. **采集器上线状态**
   - **Topic**: `/{productId}/{collectorId}/online`
   - **频率**: 启动时发送一次，然后每5秒上报一次
   - **消息格式**:
   ```json
   {
     "deviceId": "collectorId",
     "timestamp": 1640995200000
   }
   ```

2. **子设备上线状态**
   - **Topic**: `/{productId}/{collectorId}/child/{childDeviceId}/online`
   - **频率**: 启动时发送一次，然后每5秒上报一次
   - **消息格式**:
   ```json
   {
     "deviceId": "childDeviceId",
     "timestamp": 1640995200000
   }
   ```

#### 5.2.3 属性数据上报
1. **采集器属性上报**
   - **Topic**: `/{productId}/{collectorId}/properties/report`
   - **频率**: 根据业务需求，建议1-5秒随机间隔

2. **子设备属性上报**
   - **Topic**: `/{productId}/{collectorId}/child/{childDeviceId}/properties/report`
   - **频率**: 根据业务需求，建议1-5秒随机间隔

#### 5.2.4 命令处理（必须）
1. **采集器命令处理**
   - 属性读取: `/{productId}/{collectorId}/properties/read`
   - 属性修改: `/{productId}/{collectorId}/properties/write`
   - 功能调用: `/{productId}/{collectorId}/function/invoke`

2. **子设备命令处理**
   - 属性读取: `/{productId}/{collectorId}/child/{childDeviceId}/properties/read`
   - 属性修改: `/{productId}/{collectorId}/child/{childDeviceId}/properties/write`
   - 功能调用: `/{productId}/{collectorId}/child/{childDeviceId}/function/invoke`

### 5.3 采集器接入流程

#### 5.3.1 启动流程
1. **初始化**
   - 加载设备配置（从配置文件或数据库）
   - 初始化MQTT客户端
   - 设置消息处理回调

2. **连接认证**
   - 生成JetLinks认证信息
   - 连接MQTT Broker
   - 订阅下行命令Topic

3. **设备上线**
   - 发送采集器上线消息
   - 发送所有子设备上线消息

4. **启动定时任务**
   - 启动状态上报定时器（5秒间隔）
   - 启动属性上报定时器（1-5秒随机间隔）

#### 5.3.2 运行流程
1. **状态维护**
   - 每5秒发送采集器在线状态
   - 每5秒发送所有子设备在线状态

2. **数据采集**
   - 从实际设备采集数据
   - 按配置的间隔上报属性数据

3. **命令处理**
   - 接收平台下发的命令
   - 执行相应操作
   - 发送命令回复

#### 5.3.3 错误处理
- **连接断开**: 自动重连
- **消息格式错误**: 返回400错误
- **设备离线**: 返回CLIENT_OFFLINE
- **不支持的操作**: 返回UNSUPPORTED_MESSAGE

### 5.4 关键实现要点
- **消息ID匹配**: 命令回复必须使用相同的messageId
- **时间戳同步**: 使用毫秒级时间戳
- **数据类型转换**: 属性值必须符合定义的数据类型
- **异常处理**: 实现完整的异常处理机制
- **日志记录**: 记录关键操作和错误信息

### 5.5 性能要求
- **状态上报**: 必须每5秒上报一次，确保设备在线状态
- **属性上报**: 建议1-5秒随机间隔，避免网络拥塞
- **命令响应**: 收到命令后应在3秒内回复
- **连接稳定性**: 支持断线重连，重连间隔不超过30秒

## 6. 注意事项

1. **Topic格式**: 严格按照规范使用Topic格式
2. **消息ID**: 每个消息必须包含唯一的messageId
3. **时间戳**: 使用毫秒级时间戳
4. **数据类型**: 属性值必须符合定义的数据类型
5. **在线状态**: 定期发送在线消息保持设备状态
6. **命令回复**: 收到命令后必须及时回复
7. **错误处理**: 实现完整的错误处理机制

## 7. 版本兼容性

- 本规范基于JetLinks 1.10.0-SNAPSHOT
- 兼容jetlinks-official-protocol 2.0-SNAPSHOT
- 支持MQTT 3.1.1协议
- 向后兼容JetLinks 1.1.6版本

## 8. 属性上报规范

### 8.1 设备上报方式
**JetLinks协议要求每个设备独立上报数据，不支持批量设备上报。**

### 8.2 单设备上报优势

#### 8.2.1 协议设计优势
- **Topic结构**: 每个Topic包含具体deviceId，便于消息路由和处理
- **消息路由**: JetLinks根据deviceId进行精确的消息路由
- **设备认证**: 每个设备独立的认证和会话管理

#### 8.2.2 技术架构优势
- **设备隔离**: 每个设备的数据独立处理和存储
- **权限控制**: 支持不同设备的独立数据访问权限
- **故障隔离**: 单个设备故障不影响其他设备的数据上报
- **监控告警**: 针对每个设备进行独立的监控和告警

#### 8.2.3 数据管理优势
- **设备状态**: 独立维护每个设备的在线/离线状态
- **数据追溯**: 精确追溯到具体设备的数据来源
- **设备管理**: 支持设备的独立配置、升级、控制等操作

### 8.3 单设备上报的好处

#### 8.3.1 系统稳定性
- **故障隔离**: 单个设备故障不影响其他设备的数据上报
- **错误处理**: 可以针对特定设备进行精确的错误处理和重试
- **系统负载**: 避免大批量消息对系统造成的冲击

#### 8.3.2 数据管理
- **数据追溯**: 能够精确追溯到每个设备的数据来源
- **设备状态**: 独立维护每个设备的在线/离线状态
- **权限控制**: 支持不同设备的独立权限管理

#### 8.3.3 运维便利
- **监控告警**: 可以针对每个设备进行独立的监控和告警
- **设备管理**: 支持设备的独立配置、升级、控制等操作
- **问题定位**: 便于快速定位和解决特定设备的问题

### 8.4 实现要求
- **采集器**: 必须为每个设备单独生成上报消息
- **Topic使用**: 严格按照`/{productId}/{deviceId}/`格式使用Topic
- **消息独立**: 每个设备的消息必须独立发送
- **设备管理**: 维护每个设备的独立状态和配置

