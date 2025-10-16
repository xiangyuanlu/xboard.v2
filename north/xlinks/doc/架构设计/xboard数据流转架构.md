# xboard 主服务数据获取与流转架构

## 📚 架构概览

AU02 系统采用**模块化插件架构**，xboard 主服务通过**消息队列（IQueue）**实现数据在各个应用模块之间的流转。

```
┌──────────────────────────────────────────────────────────────────┐
│                        xboard.v2 主服务                            │
│                                                                    │
│  ┌─────────────┐   ┌─────────────┐   ┌─────────────────────┐    │
│  │  Collect App│──→│ Process App │──→│   North App         │    │
│  │  (采集平台) │   │  (处理平台) │   │  (北向平台)          │    │
│  └─────────────┘   └─────────────┘   └─────────────────────┘    │
│       ↓ 采集          ↓ 消息队列         ↓ 分发到各插件         │
│  ┌─────────────┐   ┌─────────────┐   ┌─────────────────────┐    │
│  │  驱动插件    │   │   IQueue    │   │  xlinks / mqtt /    │    │
│  │  Modbus     │   │ (chan/lock) │   │  iec61850 / ...     │    │
│  │  IEC61850   │   │             │   │                     │    │
│  │  ...        │   │ SpotValue   │   │  (动态库插件)        │    │
│  └─────────────┘   └─────────────┘   └─────────────────────┘    │
└──────────────────────────────────────────────────────────────────┘
```

---

## 🔄 数据流转全过程

### 阶段 1：设备数据采集（Collect App）

**位置**：`xboard.v2/internal/app/collect/`

#### 1.1 驱动层采集

```cpp
// 驱动插件（例如 Modbus）
class ModbusAgent : public IAgent {
  void CollectData(BoardInfo& board, std::vector<SpotValue>& spots) {
    // 1. 通过 Modbus 协议读取 PLC 数据
    // 2. 将原始数据转换为 SpotValue 结构
    spots.push_back(spotValue);
  }
};
```

**SpotValue 数据结构**：
```cpp
struct SpotValue {
  uint32_t id;              // 测点序号
  std::string resource_id;  // 资源ID（例如："0_1_6"）
  std::string value;        // 测点值
  uint64_t timestamp;       // 时间戳（秒）
  uint64_t time_ms;         // 时间戳（毫秒）
  uint64_t collect_ms;      // 采集时间
  XbrotherStatus status;    // 测点状态
  // ... 其他字段
};
```

#### 1.2 采集应用处理

```cpp
// collect_app.cc
int CollectApp::PushValue(const SpotValue& bv, 
                          const std::vector<SpotValue>& svs) {
  // 1. 检查设备状态
  if (bv.status == XbrotherStatus::UnKown) {
    return;
  }
  
  // 2. 过滤无变化的测点值（减少数据量）
  std::vector<SpotValue> svsNew;
  for (auto& sv : svs) {
    if (checkSpotValueIsSend(sv) || boardIsSend) {
      // 3. 应用取代功能（substitute）
      substitute(sv_cp);
      svsNew.push_back(sv_cp);
    }
  }
  
  // 4. 发布到 Process App
  processApp_->Publish("value", bv, svsNew);
}
```

**配置文件**：`configs/collect.json`
```json
{
  "publish": {
    "valueTopic": "value",      // 测点值主题
    "eventTopic": "event",      // 事件主题
    "pushInterval": 60          // 推送间隔
  }
}
```

---

### 阶段 2：数据处理与分发（Process App）

**位置**：`xboard.v2/internal/app/process/`

#### 2.1 消息队列管理

Process App 是核心的**消息总线**，管理所有应用之间的数据流转。

```cpp
// process_app.cc
int ProcessApp::Publish(const std::string& topicName, 
                        const SpotValue& bv,
                        const std::vector<SpotValue>& svs) {
  // 1. 投递到线程池异步处理
  pool_->enqueue(&ProcessApp::processFunc, this, topicName, bv, svs);
  return SUCCESS_X;
}

int ProcessApp::processFunc(const std::string& topicName, 
                             const SpotValue& bv,
                             const std::vector<SpotValue>& svs) {
  // 2. 根据 topic 查找订阅的队列
  std::vector<std::shared_ptr<IQueue>> queues;
  queueMgr_->FindQueuesByTopic(topicName, queues);
  
  // 3. 应用处理器（可选）
  for (auto& processor : processors) {
    processor->Process(tmpBV.get(), tmpSVS.get(), this);
  }
  
  // 4. 包装数据并推送到队列
  std::shared_ptr<SpotValueWrapper> wrapper = 
    std::make_shared<SpotValueWrapper>(tmpBV, tmpSVS);
  queue->Push(wrapper);
}
```

**SpotValueWrapper 结构**：
```cpp
struct SpotValueWrapper {
  std::shared_ptr<SpotValue> boardinfo;           // 设备信息
  std::shared_ptr<std::vector<SpotValue>> spotvalues;  // 测点列表
};
```

#### 2.2 消息队列类型

**IQueue 接口**：支持两种队列实现

1. **Chan 队列**（无锁，高性能）
   - 基于 `chan` 库实现
   - 适合高频数据流转

2. **Lock 队列**（互斥锁，可靠）
   - 基于 `std::mutex` 实现
   - 适合低频、关键数据

**配置示例**：`configs/north.json`
```json
{
  "subscribe": {
    "valueQueue": {
      "topic": "value",          // 订阅的主题
      "queue": "north.value",    // 队列名称
      "type": "chan",            // 队列类型
      "capacity": 10000,         // 队列容量
      "processors": []           // 处理器链
    }
  }
}
```

---

### 阶段 3：北向数据上报（North App）

**位置**：`xboard.v2/internal/app/north/`

#### 3.1 North App 订阅队列

```cpp
// north_app.cc
int NorthApp::Init(const std::string& confPath) {
  // 1. 加载配置
  loadConfig(confPath);
  
  // 2. 订阅测点值队列
  m_valueQueue = Subscribe(cfg_->subscribe.valueQueue);
  
  // 3. 订阅事件队列
  m_eventQueue = SubscribeEvent(cfg_->subscribe.eventQueue);
  
  // 4. 启动接收线程
  m_threadValue = std::thread(&NorthApp::RecvSpotValue, this);
  m_threadEvent = std::thread(&NorthApp::RecvEvent, this);
}
```

#### 3.2 接收测点值

```cpp
void NorthApp::RecvSpotValue() {
  std::shared_ptr<SpotValueWrapper> wrapper;
  
  while (m_run) {
    // 1. 从队列中取数据（阻塞）
    bool hasValue = m_valueQueue->Pop(wrapper);
    
    if (hasValue) {
      // 2. 分发给所有北向插件
      for (auto& center : m_centers) {
        center->PushValue(wrapper->boardinfo, wrapper->spotvalues);
      }
    }
  }
}
```

---

### 阶段 4：北向插件处理（xlinks / mqtt / ...）

**位置**：`xboard.v2/north/xlinks/`

#### 4.1 xlinksCenter 接收数据

```cpp
// xlinks_center.cpp
void xlinksCenter::RecvSpotValue() {
  while (m_runSpotValue) {
    std::shared_ptr<SpotValueWrapper> wrapper;
    
    // 1. 从 North App 的队列中取数据
    bool hasValue = m_spotValueQueue->Pop(wrapper);
    
    if (hasValue) {
      // 2. 调用 PushValue 处理
      PushValue(wrapper->boardinfo, wrapper->spotvalues);
    }
  }
}
```

#### 4.2 数据处理与分组

```cpp
void xlinksCenter::PushValue(std::shared_ptr<SpotValue> header,
                              std::shared_ptr<std::vector<SpotValue>> body) {
  // 1. 按 (deviceId, timestamp) 二级分组
  std::map<std::string, std::map<uint64_t, std::vector<SpotValue>>> deviceTimeGroups;
  
  for (const auto& spot : *body) {
    // 2. 解析 resource_id: "0_1_6" → deviceId="0_1", propertyId="6"
    std::string resourceId = spot.resource_id.substr(0, lastUnderscorePos);
    
    // 3. 查询设备编码映射
    std::string deviceId = XlinksDeviceMapper::GetInstance().GetDeviceId(resourceId);
    
    // 4. 按时间戳分组
    uint64_t timestampMs = spot.time_ms > 0 ? spot.time_ms : (spot.timestamp * 1000);
    deviceTimeGroups[deviceId][timestampMs].push_back(spot);
  }
  
  // 5. 为每个 (deviceId, timestamp) 生成独立消息
  for (const auto& devicePair : deviceTimeGroups) {
    for (const auto& timePair : devicePair.second) {
      // 构建 JetLinks 消息
      nlohmann::json j;
      j["deviceId"] = deviceId;
      j["timestamp"] = timestampMs;
      j["properties"] = properties;
      
      // 6. 发送到 MQTT
      client->PushValueForDevice(payload, deviceId);
    }
  }
}
```

#### 4.3 MQTT 客户端发送

```cpp
// xlinks_client.cpp
void xlinksClient::PushValueForDevice(const std::string& data, 
                                      const std::string& deviceId) {
  // 1. 使用 Topic 管理器生成 Topic
  std::string topic = m_topicManager->GetChildDevicePropertiesReport(deviceId);
  // Topic: /{productId}/{gatewayId}/child/{deviceId}/properties/report
  
  // 2. 发送到 MQTT Broker
  bool ret = PushToServer(data, topic, 1, 0);
}
```

---

## 📊 完整数据流图

```
┌─────────────────────────────────────────────────────────────────────────┐
│                            数据流转全过程                                │
└─────────────────────────────────────────────────────────────────────────┘

┌──────────────┐
│   设备层      │  PLC / 传感器 / 仪表 / ...
└──────┬───────┘
       │ Modbus / IEC61850 / BACnet / SNMP / ...
       ↓
┌──────────────────────────────────────────────────────────────┐
│ 1. Collect App (采集平台)                                     │
│    ┌──────────────────────────────────────┐                  │
│    │ 驱动插件 (libmodbus.so, ...)         │                  │
│    │   - 协议解析                          │                  │
│    │   - 数据采集                          │                  │
│    │   - 生成 SpotValue                    │                  │
│    └────────────┬─────────────────────────┘                  │
│                 ↓                                             │
│    ┌──────────────────────────────────────┐                  │
│    │ CollectApp::PushValue()              │                  │
│    │   - 过滤无变化数据                    │                  │
│    │   - 应用取代规则                      │                  │
│    │   - Publish("value", bv, svs)        │                  │
│    └────────────┬─────────────────────────┘                  │
└─────────────────┼────────────────────────────────────────────┘
                  │
                  │ Topic: "value"
                  ↓
┌──────────────────────────────────────────────────────────────┐
│ 2. Process App (处理平台 - 消息总线)                          │
│    ┌──────────────────────────────────────┐                  │
│    │ ProcessApp::Publish()                │                  │
│    │   - 线程池异步处理                    │                  │
│    └────────────┬─────────────────────────┘                  │
│                 ↓                                             │
│    ┌──────────────────────────────────────┐                  │
│    │ ProcessApp::processFunc()            │                  │
│    │   - 查找订阅队列 (by topic)          │                  │
│    │   - 应用处理器链 (可选)              │                  │
│    │   - 包装为 SpotValueWrapper          │                  │
│    │   - 推送到 IQueue                    │                  │
│    └────────────┬─────────────────────────┘                  │
└─────────────────┼────────────────────────────────────────────┘
                  │
                  │ IQueue (north.value)
                  │ Type: chan / lock
                  │ Capacity: 10000
                  ↓
┌──────────────────────────────────────────────────────────────┐
│ 3. North App (北向平台)                                       │
│    ┌──────────────────────────────────────┐                  │
│    │ NorthApp::RecvSpotValue()            │                  │
│    │   - queue->Pop(wrapper)              │                  │
│    │   - 分发给所有 Center                │                  │
│    └────────────┬─────────────────────────┘                  │
└─────────────────┼────────────────────────────────────────────┘
                  │
                  │ 分发到各北向插件
                  ├──────────────┬──────────────┬────────────┐
                  ↓              ↓              ↓            ↓
         ┌─────────────┐ ┌─────────────┐ ┌─────────┐ ┌─────────┐
         │ xlinks      │ │ mqtt        │ │ iec61850│ │ opcua   │
         │ Center      │ │ Center      │ │ Center  │ │ Center  │
         └──────┬──────┘ └──────┬──────┘ └────┬────┘ └────┬────┘
                │                │              │           │
                ↓                ↓              ↓           ↓
┌──────────────────────────────────────────────────────────────┐
│ 4. 北向插件处理 (xlinks 示例)                                 │
│    ┌──────────────────────────────────────┐                  │
│    │ xlinksCenter::RecvSpotValue()        │                  │
│    │   - 从队列读取数据                    │                  │
│    └────────────┬─────────────────────────┘                  │
│                 ↓                                             │
│    ┌──────────────────────────────────────┐                  │
│    │ xlinksCenter::PushValue()            │                  │
│    │   - 解析 resource_id                 │                  │
│    │   - 查询 device_id 映射              │                  │
│    │   - 按 (deviceId, timestamp) 分组   │                  │
│    │   - 构建 JetLinks 消息               │                  │
│    └────────────┬─────────────────────────┘                  │
│                 ↓                                             │
│    ┌──────────────────────────────────────┐                  │
│    │ xlinksClient::PushValueForDevice()   │                  │
│    │   - 生成 MQTT Topic                  │                  │
│    │   - mosquitto_publish()              │                  │
│    └────────────┬─────────────────────────┘                  │
└─────────────────┼────────────────────────────────────────────┘
                  │
                  │ MQTT Protocol
                  ↓
         ┌────────────────┐
         │  MQTT Broker   │  Mosquitto / EMQ / ...
         │  (JetLinks)    │
         └────────────────┘
```

---

## 🔑 关键数据结构

### SpotValue（测点值）

```cpp
struct SpotValue {
  // 标识信息
  uint32_t id;              // 测点序号
  std::string resource_id;  // 资源ID（格式：{设备ID}_{测点ID}）
  std::string standard_id;  // 标准化ID
  
  // 数据信息
  std::string value;        // 测点值
  uint16_t quality;         // 数据品质
  uint16_t spot_type;       // 测点类型（模拟/数字/控制/告警/配置）
  XbrotherStatus status;    // 测点状态
  
  // 时间信息
  uint64_t timestamp;       // 时间戳（秒）
  uint64_t time_ms;         // 数据时间（毫秒）
  uint64_t collect_ms;      // 采集时间（毫秒）
  
  // 其他
  uint32_t labels;          // 标签
  uint64_t reserve1;        // 预留字段1
  uint64_t reserve2;        // 预留字段2
  std::string reserve3;     // 预留字段3（取代值）
  std::string reserve4;     // 预留字段4（模拟值）
};
```

### SpotValueWrapper（数据包装）

```cpp
struct SpotValueWrapper {
  std::shared_ptr<SpotValue> boardinfo;                    // 设备状态
  std::shared_ptr<std::vector<SpotValue>> spotvalues;     // 测点列表
  
  SpotValueWrapper(std::shared_ptr<SpotValue> board,
                   std::shared_ptr<std::vector<SpotValue>> spots)
      : boardinfo(board), spotvalues(spots) {}
};
```

### EventInfo（事件信息）

```cpp
struct EventInfo {
  std::string resource_id;  // 资源ID
  std::string event_type;   // 事件类型
  std::string event_level;  // 事件等级
  std::string description;  // 事件描述
  uint64_t timestamp;       // 时间戳
  nlohmann::json extends;   // 扩展信息
};
```

---

## 📋 配置文件说明

### 1. apps.json - 应用模块配置

**位置**：`xboard.v2/configs/apps.json`

```json
{
  "apps": [
    {
      "name": "collect",
      "desc": "南向平台",
      "plugin": "libcollect_app.so",
      "enable": true,
      "deps": "process",              // 依赖 process 模块
      "conf": "@RUNPATH@/config/collect.json"
    },
    {
      "name": "process",
      "desc": "处理平台",
      "plugin": "libprocess_app.so",
      "enable": true,
      "deps": "",                     // 无依赖
      "conf": "@RUNPATH@/config/process.json"
    },
    {
      "name": "north",
      "desc": "北向平台",
      "plugin": "libnorth_app.so",
      "enable": true,
      "deps": "process,collect",      // 依赖 process 和 collect
      "conf": "@RUNPATH@/config/north.json"
    }
  ]
}
```

**依赖关系**：
- `collect` 依赖 `process`（发布数据）
- `north` 依赖 `process`（订阅数据）
- `process` 作为消息总线，无依赖

### 2. collect.json - 采集配置

```json
{
  "publish": {
    "valueTopic": "value",      // 测点值主题
    "eventTopic": "event",      // 事件主题
    "pushInterval": 60          // 推送间隔（秒）
  },
  "resource": {
    "mode": "http",             // 资源获取模式
    "ip": "127.0.0.1",
    "port": 6500,
    "list_uri": "/api/v3/xboard/device/list"
  }
}
```

### 3. north.json - 北向配置

```json
{
  "subscribe": {
    "valueQueue": {
      "topic": "value",          // 订阅的主题
      "queue": "north.value",    // 队列名称
      "type": "chan",            // 队列类型（chan/lock）
      "capacity": 10000,         // 队列容量
      "processors": []           // 处理器链
    },
    "eventQueue": {
      "topic": "event",
      "queue": "north.event",
      "type": "chan",
      "capacity": 1000,
      "processors": []
    }
  }
}
```

---

## 🚀 性能特点

### 1. 异步处理

- **线程池**：Process App 使用线程池异步处理消息
- **非阻塞**：采集和北向处理互不阻塞

### 2. 队列缓冲

- **大容量**：value 队列容量 10000，event 队列容量 1000
- **防丢失**：队列满时会记录错误，但不阻塞上游

### 3. 数据过滤

- **变化检测**：只推送有变化的测点值
- **状态过滤**：过滤无效状态的数据

### 4. 直推模式（PUSHDIRECT）

```cpp
#ifdef PUSHDIRECT
  // 直接传递指针，避免序列化开销
  processApp_->Publish("value", bv, svsNew);
#else
  // 使用 Protobuf 序列化（向后兼容）
  request.SerializeToString(&data);
  processApp_->Publish("value", data);
#endif
```

---

## 💡 设备编码映射

### 为什么需要映射？

AU02 内部使用 `resource_id`（例如 `"0_1"`），但北向平台需要用户自定义的 `device_id`（例如 `"PLC_001"`）。

### 映射流程

```cpp
// SpotValue.resource_id = "0_1_6"
//   ↓ 解析
// resourceId = "0_1", propertyId = "6"
//   ↓ 映射
std::string deviceId = XlinksDeviceMapper::GetInstance().GetDeviceId("0_1");
// deviceId = "PLC_001" (从数据库或配置获取)
//   ↓ 使用
j["deviceId"] = deviceId;  // JetLinks 消息中使用 "PLC_001"
```

### 映射器实现

```cpp
class XlinksDeviceMapper {
public:
  static XlinksDeviceMapper& GetInstance();
  
  // 添加映射
  void AddMapping(const std::string& resourceId, 
                  const std::string& deviceId);
  
  // 查询设备编码
  std::string GetDeviceId(const std::string& resourceId);
};
```

**详细文档**：`设备编码映射说明.md`

---

## 📖 总结

### 数据流转路径

```
设备层 
  → 驱动插件 (Modbus/IEC61850/...)
    → Collect App (采集、过滤)
      → Process App (消息总线、队列管理)
        → North App (分发)
          → 北向插件 (xlinks/mqtt/...)
            → MQTT Broker (JetLinks/EMQ/...)
```

### 关键组件

1. **Collect App**：数据采集、过滤、取代
2. **Process App**：消息总线、队列管理、处理器链
3. **North App**：订阅队列、分发数据
4. **北向插件**：协议适配、数据转换、上报

### 设计优势

- ✅ **解耦**：通过消息队列解耦各模块
- ✅ **异步**：线程池异步处理，互不阻塞
- ✅ **可靠**：队列缓冲，防止数据丢失
- ✅ **高效**：PUSHDIRECT 模式避免序列化开销
- ✅ **可扩展**：插件化设计，易于添加新协议

