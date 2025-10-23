# xboard 作为 KE 采集组件的配置加载和运行流程分析

**基于**: collect_ke.json 配置文件和 KE 模式代码分析  
**分析时间**: 2025-10-23

---

## 📋 目录

1. [KE 模式概述](#ke-模式概述)
2. [配置加载流程](#配置加载流程)
3. [运行流程分析](#运行流程分析)
4. [数据流转机制](#数据流转机制)
5. [关键组件分析](#关键组件分析)
6. [与标准模式对比](#与标准模式对比)

---

## 🏗️ KE 模式概述

### KE 产品定位

```
┌──────────────────────────────────────────────────────────────────┐
│                        KE 产品架构                                │
└──────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────┐
│  KE 管理平台 (KE Management Platform)                             │
│  - 设备配置管理                                                   │
│  - 数据采集策略                                                   │
│  - 系统监控                                                       │
│  - 端口: 6211                                                    │
└──────────┬───────────────────────────────────────────────────────┘
           │ HTTP API
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  xboard (KE 采集组件)                                             │
│  - 数据采集                                                       │
│  - 数据处理                                                       │
│  - 北向上报                                                       │
│  - 端口: 6101                                                    │
└──────────┬───────────────────────────────────────────────────────┘
           │ 数据上报
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  外部系统 (NATS/其他北向)                                         │
└──────────────────────────────────────────────────────────────────┘
```

### KE 模式特点

| 特点 | KE 模式 | 标准模式 |
|------|---------|----------|
| **配置来源** | KE 管理平台 (6211) | xweb (6500) |
| **资源管理** | `http_ke` 模式 | `http` 模式 |
| **设备接口** | `/api/v3/link/board/*` | `/api/v3/xboard/device/*` |
| **数据格式** | KE 专用格式 | 标准格式 |
| **部署方式** | 嵌入式组件 | 独立服务 |

---

## 🔄 配置加载流程

### 1. KE 模式配置结构

```json
{
    "common": {
        "version": "v3",
        "product": "ke"                    // ✅ KE 产品标识
    },
    "resource": {
        "mode": "http_ke",                 // ✅ KE 资源管理模式
        "ip": "127.0.0.1",                // KE 管理平台 IP
        "port": 6211,                     // KE 管理平台端口
        "retry_times": 3,
        "timeout": 30000,
        "per_count": 10000,
        "list_uri": "/api/v3/link/board/list",    // ✅ KE 设备列表接口
        "info_uri": "/api/v3/link/board",         // ✅ KE 设备信息接口
        "count_uri": "/api/v3/link/board/count"   // ✅ KE 设备数量接口
    },
    "agent_manager": {
        "agents": "@RUNTIME_ROOTFS@/opt/xbrother/xboard/plugins/agents.json",
        "template_path": "@RUNTIME_ROOTFS@/opt/data/glusterfsdata/mount/xtemplate.v2/drivers",
        "protocol_path": "@RUNTIME_ROOTFS@/opt/data/glusterfsdata/mount/xtemplate.v2/protocol",
        "plugin_path": "@RUNTIME_ROOTFS@/opt/xbrother/xboard/plugins"
    },
    "datatransit": {
        "local": {"capacity": 1000},
        "remote": {
            "ip": "127.0.0.1",
            "port": 6101,                 // xboard API 端口
            "maxConnection": 100
        }
    },
    "publish": {
        "valueTopic": "value",
        "eventTopic": "event",
        "pushInterval": 60
    },
    "north_nats": {
        "target": "nats://127.0.0.1:6882",  // ✅ NATS 北向
        "guid": "blob-port:6950",
        "protocol": "nats",
        "format": "json"
    }
}
```

### 2. KE 模式启动流程

```
┌──────────────────────────────────────────────────────────────────┐
│                    KE 模式启动流程                                │
└──────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────┐
│  xboard 启动 (KE 模式)                                            │
│  cmd/xboard/main.cpp                                             │
└──────────┬───────────────────────────────────────────────────────┘
           │
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  1. 加载 collect_ke.json 配置                                    │
│     - 识别 product: "ke"                                         │
│     - 设置 resource.mode: "http_ke"                              │
│     - 配置 KE 管理平台连接参数                                   │
└──────────┬───────────────────────────────────────────────────────┘
           │
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  2. 初始化 Collect App (KE 模式)                                 │
│     - 创建 ResourceManager (http_ke 模式)                        │
│     - 配置 KE API 连接                                           │
│     - 初始化 AgentManager                                        │
└──────────┬───────────────────────────────────────────────────────┘
           │
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  3. 从 KE 管理平台加载设备配置                                    │
│     HTTP GET http://127.0.0.1:6211/api/v3/link/board/list        │
│                                                                  │
│  响应格式 (KE 专用):                                             │
│  {                                                               │
│    "devices": [                                                  │
│      {                                                           │
│        "resource_id": "device_001",                              │
│        "name": "PLC设备",                                        │
│        "protocol": "modbus",                                    │
│        "is_collect": true,                                      │
│        "is_simulated": false,                                   │
│        "device_type": "1"                                       │
│      }                                                           │
│    ]                                                             │
│  }                                                               │
└──────────┬───────────────────────────────────────────────────────┘
           │
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  4. 解析并创建 BoardItem4KE                                      │
│     - 使用 KE 专用数据结构                                       │
│     - 兼容 KE 字段格式                                           │
│     - 初始化 Agent                                               │
└──────────┬───────────────────────────────────────────────────────┘
           │
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  5. 启动数据采集                                                 │
│     - 启动采集线程                                               │
│     - 开始定时采集                                               │
│     - 数据推送到 NATS                                            │
└──────────────────────────────────────────────────────────────────┘
```

### 3. KE 设备配置加载详细流程

```cpp
// internal/app/collect/collect_app.cc
class CollectApp {
public:
  // KE 模式设备同步接口
  int SynPostDevice(const BoardList* request, CommonMsg2* response) {
    int ret = 0;
    int size = request->board_list_size();
    
    for (int i = 0; i < size; ++i) {
      // ✅ 创建 KE 专用设备对象
      auto bi = std::make_shared<resource::BoardItem4KE>();
      auto brd = request->board_list(i);
      
      // ✅ 设置 KE 格式字段
      bi->resource_id = brd.resource_id();
      bi->name = brd.name();
      bi->protocol = brd.protocol();
      bi->limit_interval = brd.limit_interval();
      bi->is_collect = brd.is_collect();
      bi->transfer = brd.transfer();
      bi->status_rule = brd.status_rule();
      bi->board_type = brd.device_type();      // ✅ KE 字段映射
      bi->is_virtual = brd.is_virtual();        // ✅ KE 虚拟设备标识
      
      // ✅ 同步更新设备
      ret = synUpdateBoard(bi);
      
      if (ret != SUCCESS_X) {
        response->set_error_code(std::to_string(ret));
        return ret;
      }
    }
    
    response->set_error_code(std::to_string(ret));
    response->set_error_msg("success");
    return SUCCESS_X;
  }
};
```

---

## 🔄 运行流程分析

### 1. KE 模式数据采集流程

```
┌──────────────────────────────────────────────────────────────────┐
│                    KE 模式数据采集流程                            │
└──────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────┐
│  硬件设备/传感器                                                  │
└──────────┬───────────────────────────────────────────────────────┘
           │ Modbus/IEC61850/...
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  Collect App - Agent (KE 模式)                                   │
│  1. 定时采集数据                                                  │
│  2. 构建 SpotValueKE 消息                                         │
│  3. 推送到内部队列                                                │
└──────────┬───────────────────────────────────────────────────────┘
           │ IQueue (内部消息队列)
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  Process App                                                     │
│  1. 数据处理（换算、过滤等）                                      │
│  2. 转换为 KE 格式                                               │
│  3. 转发到北向队列                                                │
└──────────┬───────────────────────────────────────────────────────┘
           │ IQueue
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  North App → NATS Center                                         │
│  1. 从队列取数据                                                  │
│  2. 构建 NATS 消息                                                │
│  3. 发送到 NATS Broker                                            │
└──────────┬───────────────────────────────────────────────────────┘
           │ NATS
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  外部系统 (KE 管理平台/其他系统)                                  │
└──────────────────────────────────────────────────────────────────┘

同时并行:

┌──────────────────────────────────────────────────────────────────┐
│  API App (KE 专用接口)                                            │
│  - /collect/value (GET/POST)                                     │
│  - 提供 KE 格式的数据查询接口                                     │
└──────────────────────────────────────────────────────────────────┘
```

### 2. KE 专用 API 接口

```cpp
// internal/app/api/api_app.cc
class ApiApp {
public:
  // KE 模式数据查询接口
  void GetValueKE(const handy::HttpConnPtr &conn) {
    // 检查业务服务是否正常
    auto app = getCollectApp();
    if (app == nullptr) {
      sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
      return;
    }
    
    // 检查 HTTP 请求合法性
    auto req = conn.getRequest();
    auto it = req.args.find("resource_id");
    if (it == req.args.end()) {
      sendERROR(conn, PARAMS_ERROR, "");
      return;
    }
    
    // 构造业务接口参数
    ResourceID request;
    request.set_resource_id(it->second);
    
    // ✅ 调用 KE 专用接口
    GetValueKEResp response;
    int ret = app->GetValueKE(&request, &response);
    
    if (ret != SUCCESS_X) {
      sendERROR(conn, ret, getErrMsg(ret));
      return;
    }
    
    // ✅ KE 格式响应
    response.set_resource_id(it->second);
    response.set_version("2.0");
    response.set_debug_id(std::to_string(std::time(nullptr)));
    
    // 返回 JSON 格式
    std::string json;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(response, &json, jsop);
    
    sendOK4(conn, json);
  }
  
  // KE 模式数据推送接口
  void PostValueKE(const handy::HttpConnPtr &conn) {
    // 检查业务服务
    auto app = getCollectApp();
    if (app == nullptr) {
      sendERROR(conn, APP_START_ERROR, getErrMsg(APP_START_ERROR));
      return;
    }
    
    // 解析请求
    PostValueReq request;
    auto body = conn.getRequest().getBody();
    auto sts = JsonStringToMessage(StringPiece(body.data(), body.size()), &request);
    
    if (!sts.ok()) {
      Error("{} Json format error :{}", __FUNCTION__, body.toString());
      sendERROR(conn, PARAMS_ERROR, getErrMsg(PARAMS_ERROR));
      return;
    }
    
    // ✅ 调用 KE 专用推送接口
    PostValueKEResp response;
    int ret = app->PostValueKE(&request, &response);
    
    if (ret != SUCCESS_X) {
      sendERROR(conn, ret, getErrMsg(ret));
      return;
    }
    
    // 返回结果
    std::string json;
    MessageToJsonString(response, &json);
    sendOK4(conn, json);
  }
};
```

### 3. KE 数据格式处理

```cpp
// internal/app/collect/collect_app.cc
class CollectApp {
public:
  // KE 模式数据查询
  int GetValueKE(const ResourceID* request, GetValueKEResp* response) {
    // 定位 Agent
    const std::string& resID = request->resource_id();
    auto agent = findAgentByResourceID(resID);
    if (agent == nullptr) {
      return AGENT_BOARD_ERROR;
    }
    
    // 获取当前值
    std::vector<SpotValue> spots;
    int ret = agent->GetCurrentValue(resID, spots);
    if (ret != SUCCESS_X) {
      return ret;
    }
    
    // ✅ 转换为 KE 格式
    for (const auto& spot : spots) {
      internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
      sv->set_resource_id(spot.resource_id);
      sv->set_value(spot.value);
      sv->set_time_ms(spot.time_ms);
      sv->set_quality(spot.quality);
    }
    
    return SUCCESS_X;
  }
  
  // KE 模式数据推送
  int PostValueKE(const PostValueReq* request, PostValueKEResp* response) {
    // 定位 Agent
    const std::string& resID = request->resource_id();
    auto agent = findAgentByResourceID(resID);
    if (agent == nullptr) {
      return AGENT_BOARD_ERROR;
    }
    
    // 处理推送数据
    std::vector<SpotValue> spots;
    for (const auto& spot : request->spots()) {
      SpotValue sv;
      sv.resource_id = spot.resource_id();
      sv.value = spot.value();
      sv.time_ms = spot.time_ms();
      sv.quality = spot.quality();
      spots.push_back(sv);
    }
    
    // 推送到 Agent
    int ret = agent->PostValue(resID, spots);
    if (ret != SUCCESS_X) {
      return ret;
    }
    
    // ✅ 返回 KE 格式响应
    for (const auto& spot : spots) {
      internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
      sv->set_resource_id(spot.resource_id);
      sv->set_value(spot.value);
      sv->set_time_ms(spot.time_ms);
      sv->set_quality(spot.quality);
    }
    
    return SUCCESS_X;
  }
};
```

---

## 💾 数据流转机制

### 1. KE 模式数据流转架构

```
┌──────────────────────────────────────────────────────────────────┐
│                    KE 模式数据流转架构                            │
└──────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────┐
│  KE 管理平台 (6211)                                              │
│  - 设备配置管理                                                   │
│  - 采集策略配置                                                   │
│  - 系统监控                                                       │
└──────────┬───────────────────────────────────────────────────────┘
           │ HTTP API (配置下发)
           │ POST /api/v3/link/board
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  xboard Collect App                                              │
│  - 接收设备配置                                                   │
│  - 管理 Agent                                                     │
│  - 数据采集                                                       │
└──────────┬───────────────────────────────────────────────────────┘
           │ 采集数据
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  xboard Process App                                              │
│  - 数据处理                                                       │
│  - 格式转换                                                       │
│  - 数据过滤                                                       │
└──────────┬───────────────────────────────────────────────────────┘
           │ 处理后的数据
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  xboard North App                                                │
│  - NATS 北向                                                     │
│  - 数据上报                                                       │
└──────────┬───────────────────────────────────────────────────────┘
           │ NATS (nats://127.0.0.1:6882)
           ↓
┌──────────────────────────────────────────────────────────────────┐
│  外部系统                                                        │
│  - KE 管理平台                                                   │
│  - 其他业务系统                                                   │
└──────────────────────────────────────────────────────────────────┘

同时提供:

┌──────────────────────────────────────────────────────────────────┐
│  xboard API App (6101)                                           │
│  - /collect/value (GET) - 数据查询                               │
│  - /collect/value (POST) - 数据推送                             │
│  - /debug - 调试接口                                             │
│  - /status - 状态查询                                            │
└──────────────────────────────────────────────────────────────────┘
```

### 2. KE 专用数据结构

```cpp
// pkg/cmdbapi/resource.h
struct BoardItem4KE : public IBoardItem {
  std::string resource_id;    // 设备资源ID
  std::string name;           // 设备名称
  std::string board_type;     // 设备类型
  std::string protocol;        // 协议类型
  int is_collect;             // 是否采集
  int limit_interval;         // 采集间隔
  std::string transfer;       // 传输参数
  std::string status_rule;    // 状态规则
  bool is_virtual;            // ✅ KE 新增：是否虚拟设备
  
  // ✅ KE 兼容字段映射
  XPACK(A(resource_id, "resource_id"),
        A(name, "name"),
        A(board_type, "device_type"),      // KE 字段映射
        A(protocol, "protocol"),
        A(is_collect, "is_collect"),
        A(limit_interval, "limit_interval"),
        A(transfer, "transfer"),
        A(status_rule, "status_rule"),
        A(is_virtual, "is_simulated"));    // ✅ KE 虚拟设备字段
};

struct BoardItems4KE : public IBoardItems {
  std::vector<BoardItem4KE> boards;  // 设备列表
  
  // ✅ KE 兼容格式
  XPACK(A(boards, "devices"));        // KE 返回格式
};
```

---

## 🔧 关键组件分析

### 1. KE 资源管理器

```cpp
// internal/app/event/spot_manager/resource_manager.cc
class ResourceManager {
public:
  // KE 模式资源加载
  int LoadResources() {
    if (mode_ == "http_ke") {
      return LoadResourcesFromKE();
    } else {
      return LoadResourcesFromXweb();
    }
  }
  
private:
  // KE 模式资源加载
  int LoadResourcesFromKE() {
    // 1. 构建 KE API URL
    std::string url = "http://" + ke_ip_ + ":" + std::to_string(ke_port_) + 
                      ke_list_uri_;
    
    // 2. 发送 HTTP 请求
    auto [ec, status, resp] = http_client_->request(GET, url, timeout_);
    
    if (ec || status != 200) {
      Error("Failed to load resources from KE: {}", ec.message());
      return RESOURCE_LOAD_ERROR;
    }
    
    // 3. 解析 KE 响应
    try {
      auto json = nlohmann::json::parse(resp);
      
      if (!json.contains("devices")) {
        Error("Invalid KE response format");
        return RESOURCE_FORMAT_ERROR;
      }
      
      // 4. 转换为 BoardItem4KE
      for (auto& device : json["devices"]) {
        auto bi = std::make_shared<BoardItem4KE>();
        bi->resource_id = device["resource_id"].get<std::string>();
        bi->name = device["name"].get<std::string>();
        bi->board_type = device["device_type"].get<std::string>();
        bi->protocol = device["protocol"].get<std::string>();
        bi->is_collect = device["is_collect"].get<bool>();
        bi->is_virtual = device["is_simulated"].get<bool>();
        
        // 添加到资源列表
        resources_[bi->resource_id] = bi;
      }
      
      Info("Loaded {} resources from KE", resources_.size());
      return SUCCESS_X;
      
    } catch (const std::exception& e) {
      Error("Failed to parse KE response: {}", e.what());
      return RESOURCE_PARSE_ERROR;
    }
  }
  
private:
  std::string mode_;           // "http_ke" 或 "http"
  std::string ke_ip_;          // KE 管理平台 IP
  int ke_port_;               // KE 管理平台端口
  std::string ke_list_uri_;   // KE 设备列表接口
  std::string ke_info_uri_;   // KE 设备信息接口
};
```

### 2. KE 北向 NATS 客户端

```cpp
// north/nats/nats_center.cpp
class NatsCenter : public ICenter {
public:
  int UpdateOption(const XnorthOption& option) {
    // 1. 解析 NATS 配置
    nats_config_.target = option.target();        // nats://127.0.0.1:6882
    nats_config_.guid = option.guid();           // blob-port:6950
    nats_config_.id = option.id();               // nats-id-conf
    nats_config_.name = option.name();           // nats-name-conf
    nats_config_.protocol = option.protocol();    // nats
    nats_config_.format = option.format();       // json
    
    // 2. 创建 NATS 客户端
    nats_client_ = std::make_shared<NatsClient>(nats_config_);
    
    // 3. 启动客户端
    int ret = nats_client_->Start();
    if (ret != SUCCESS_X) {
      Error("Failed to start NATS client: {}", getErrMsg(ret));
      return ret;
    }
    
    Info("NATS client started successfully");
    return SUCCESS_X;
  }
  
  int PushValue(std::shared_ptr<std::vector<SpotValue>> body) {
    if (!nats_client_) {
      Error("NATS client not initialized");
      return NORTH_CLIENT_ERROR;
    }
    
    // 1. 转换为 JSON 格式
    nlohmann::json json_data;
    json_data["timestamp"] = std::time(nullptr);
    json_data["data"] = nlohmann::json::array();
    
    for (const auto& spot : *body) {
      nlohmann::json spot_json;
      spot_json["resource_id"] = spot.resource_id;
      spot_json["value"] = spot.value;
      spot_json["time_ms"] = spot.time_ms;
      spot_json["quality"] = spot.quality;
      json_data["data"].push_back(spot_json);
    }
    
    // 2. 发送到 NATS
    std::string json_str = json_data.dump();
    int ret = nats_client_->Publish("data", json_str);
    
    if (ret != SUCCESS_X) {
      Error("Failed to publish to NATS: {}", getErrMsg(ret));
      return ret;
    }
    
    Debug("Published {} spots to NATS", body->size());
    return SUCCESS_X;
  }
};
```

---

## 📊 与标准模式对比

### 1. 配置对比

| 配置项 | KE 模式 | 标准模式 |
|--------|---------|----------|
| **产品标识** | `"product": "ke"` | `"product": "au02"` |
| **资源模式** | `"mode": "http_ke"` | `"mode": "http"` |
| **管理平台** | KE (6211) | xweb (6500) |
| **设备接口** | `/api/v3/link/board/*` | `/api/v3/xboard/device/*` |
| **北向协议** | NATS | MQTT/HTTP |
| **数据格式** | KE 专用 | 标准格式 |

### 2. 功能对比

| 功能 | KE 模式 | 标准模式 |
|------|---------|----------|
| **设备管理** | KE 管理平台 | xweb 界面 |
| **配置下发** | HTTP API | HTTP API |
| **数据采集** | ✅ 支持 | ✅ 支持 |
| **数据处理** | ✅ 支持 | ✅ 支持 |
| **北向上报** | NATS | MQTT/HTTP |
| **API 接口** | KE 专用接口 | 标准接口 |
| **虚拟设备** | ✅ 支持 | ❌ 不支持 |

### 3. 部署对比

| 部署方式 | KE 模式 | 标准模式 |
|----------|---------|----------|
| **部署类型** | 嵌入式组件 | 独立服务 |
| **配置文件** | collect_ke.json | collect.json |
| **启动方式** | KE 平台启动 | 独立启动 |
| **监控方式** | KE 平台监控 | 独立监控 |
| **日志管理** | KE 平台管理 | 独立管理 |

---

## 🎯 KE 模式特点总结

### 优势

1. **集成度高**
   - ✅ 作为 KE 平台的嵌入式组件
   - ✅ 统一的管理和监控
   - ✅ 简化的部署和维护

2. **专用优化**
   - ✅ KE 专用数据格式
   - ✅ 虚拟设备支持
   - ✅ NATS 高性能通信

3. **配置简化**
   - ✅ 通过 KE 平台统一配置
   - ✅ 自动化的配置下发
   - ✅ 集中化的设备管理

### 限制

1. **依赖性强**
   - ⚠️ 依赖 KE 管理平台
   - ⚠️ 不能独立运行
   - ⚠️ 配置变更需要重启

2. **扩展性**
   - ⚠️ 北向协议固定为 NATS
   - ⚠️ 数据格式固定为 KE 格式
   - ⚠️ 接口相对固定

---

## 📝 总结

### KE 模式运行流程

1. **启动阶段**
   ```
   KE 平台启动 → 加载 collect_ke.json → 初始化 xboard → 连接 KE 管理平台 → 加载设备配置
   ```

2. **运行阶段**
   ```
   数据采集 → 数据处理 → NATS 上报 → KE 平台接收
   ```

3. **配置变更**
   ```
   KE 平台配置 → HTTP API 下发 → xboard 接收 → 热更新配置
   ```

### 关键特点

- ✅ **嵌入式**: 作为 KE 平台的采集组件
- ✅ **专用格式**: 使用 KE 专用的数据结构和接口
- ✅ **NATS 通信**: 通过 NATS 进行高性能数据上报
- ✅ **统一管理**: 通过 KE 平台进行统一配置和监控

xboard 在 KE 模式下是一个高度集成的数据采集组件，专门为 KE 平台优化，提供了高效、可靠的数据采集和上报能力！✨

