# AU02 配置更新流程与设备ID映射方案

## 📋 目录

1. [配置更新流程](#配置更新流程)
   - [设备配置更新流程](#设备配置更新流程)
   - [北向插件配置更新流程](#北向插件配置更新流程)
2. [设备ID映射方案](#设备id映射方案)
   - [映射需求分析](#映射需求分析)
   - [最佳实现方案](#最佳实现方案)
   - [实施步骤](#实施步骤)

---

## 🔄 配置更新流程

### 设备配置更新流程

#### 流程概述

```
┌──────────────────────────────────────────────────────────────────┐
│                    设备配置更新完整流程                            │
└──────────────────────────────────────────────────────────────────┘

┌────────────┐
│  xweb 前端  │  用户在 Web 界面配置设备
└──────┬─────┘
       │ HTTP POST
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xweb Backend (Node.js)                                      │
│   - 保存设备配置到 SQLite 数据库                            │
│   - 调用 xboard API                                         │
└──────┬──────────────────────────────────────────────────────┘
       │ HTTP POST /api/v3/xboard/device
       │ Body: {"resource_id": ["0_1", "0_2", ...]}
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xboard - API App                                            │
│   api_app.cc::PostDevice()                                  │
│   - 解析 HTTP 请求                                          │
│   - 验证参数                                                │
└──────┬──────────────────────────────────────────────────────┘
       │ 调用 Collect App 接口
       │ CollectApp::PostDevice(&request, &response)
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xboard - Collect App                                        │
│   collect_app.cc::PostDevice()                              │
│   - 遍历 resource_id 列表                                   │
│   - 将更新任务加入队列                                      │
│   - addTask(resID, DEVICE_UPDATE)                           │
└──────┬──────────────────────────────────────────────────────┘
       │ 后台线程处理队列
       │ UpdateFailTask() [独立线程]
       ↓
┌─────────────────────────────────────────────────────────────┐
│ Collect App - 设备更新处理                                  │
│   collect_app.cc::updateBoard(resID)                        │
│   - 从 xweb API 获取设备详细信息                            │
│   - GET http://127.0.0.1:6500/api/v3/xboard/device/info    │
└──────┬──────────────────────────────────────────────────────┘
       │ 收到设备详细信息（BoardInfo）
       ↓
┌─────────────────────────────────────────────────────────────┐
│ Collect App - 设备更新逻辑                                  │
│   collect_app.cc::updateBoard()                             │
│   1. 检查设备是否存在                                        │
│      - 不存在: addBoard() [新增设备]                        │
│      - 存在: 继续检查                                        │
│   2. 检查协议是否变更                                        │
│      - 变更: deleteBoard() + addBoard() [重建设备]          │
│      - 未变更: 继续                                          │
│   3. 调用 Agent 更新接口                                     │
│      - agent->UpdateBoard(boardInfo)                        │
└──────┬──────────────────────────────────────────────────────┘
       │ 更新成功
       ↓
┌─────────────────────────────────────────────────────────────┐
│ 驱动层 Agent (Modbus/IEC61850/...)                         │
│   - 更新设备连接参数                                         │
│   - 更新采集周期                                             │
│   - 更新测点列表                                             │
└─────────────────────────────────────────────────────────────┘
```

#### 关键代码解析

**1. API App 接收请求**

```cpp
// api_app.cc
void ApiApp::PostDevice(const handy::HttpConnPtr& conn) {
  // 1. 获取 Collect App 实例
  auto app = getCollectApp();
  
  // 2. 解析 HTTP Body 为 ResourceIDs
  ResourceIDs request;  // {"resource_id": ["0_1", "0_2"]}
  JsonStringToMessage(body, &request);
  
  // 3. 调用 Collect App 接口
  Empty response;
  int ret = app->PostDevice(&request, &response);
  
  // 4. 返回结果
  sendOK(conn, json);
}
```

**2. Collect App 处理更新**

```cpp
// collect_app.cc
int CollectApp::PostDevice(const ResourceIDs* request, Empty* response) {
  for (int i = 0; i < request->resource_id_size(); ++i) {
    std::string resID = request->resource_id(i);
    
    // 将更新任务加入队列（异步处理）
    addTask(resID, DEVICE_UPDATE);
  }
  return SUCCESS_X;
}

// 后台线程从队列中取任务并处理
void CollectApp::UpdateFailTask() {
  while (m_run) {
    std::pair<std::string, DeviceChangeTaskType> task;
    
    // 从队列取任务
    task = updateFailQueue_->front();
    updateFailQueue_->pop_front();
    
    switch (task.second) {
      case DEVICE_UPDATE:
        updateBoard(task.first);  // 更新设备
        break;
      case DEVICE_DELETE:
        deleteBoard(task.first);  // 删除设备
        break;
      case DEVICE_ADD:
        addBoard(task.first);     // 添加设备
        break;
    }
  }
}
```

**3. 获取设备详细信息**

```cpp
int CollectApp::updateBoard(const std::string& resID) {
  // 1. 从 xweb API 获取设备详细信息
  std::shared_ptr<resource::IBoardItem> bi;
  int ret = resourceMgr_->GetBoardInfo(resID, bi);
  
  // 2. 检查设备是否存在
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    // 设备不存在，添加新设备
    return addBoard(bi);
  }
  
  // 3. 检查协议是否变更
  std::string newAgentName;
  pluginMgr_->GetAgentName(protocol, newAgentName);
  if (findNameByAgent(agent) != newAgentName) {
    // 协议变更，先删除再添加
    deleteBoard(resID);
    return addBoard(bi);
  }
  
  // 4. 调用 Agent 更新接口
  BoardInfo boardInfo;
  constructBoardInfo(bi, boardInfo, conf);
  ret = agent->UpdateBoard(boardInfo);
  
  return ret;
}
```

#### 配置数据流

**xweb 数据库 → xboard**

```sql
-- xweb 的 devices 表结构
CREATE TABLE devices (
  id INTEGER PRIMARY KEY,
  board_id TEXT,        -- 板卡ID（例如 "0"）
  name TEXT,            -- 设备名称
  device_id TEXT,       -- 设备编码（用户自定义）
  resource_id TEXT,     -- 资源ID（内部标识，例如 "0_1"）
  protocol TEXT,        -- 协议类型
  ip TEXT,              -- 设备IP
  port INTEGER,         -- 设备端口
  -- ... 其他字段
);
```

**xboard 获取设备信息的 API**

```http
GET http://127.0.0.1:6500/api/v3/xboard/device/info?resource_id=0_1

Response:
{
  "resource_id": "0_1",
  "device_id": "PLC_001",      // ✅ 用户自定义的设备编码
  "name": "主控PLC",
  "protocol": "protocol=modbus;ip=192.168.1.10;port=502",
  "board_type": "1",
  "is_collect": true,
  // ... 其他字段
}
```

---

### 北向插件配置更新流程

#### 流程概述

```
┌──────────────────────────────────────────────────────────────────┐
│                  北向插件配置更新完整流程                          │
└──────────────────────────────────────────────────────────────────┘

┌────────────┐
│  xweb 前端  │  用户在 Web 界面配置北向插件
└──────┬─────┘
       │ HTTP POST
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xweb Backend (Node.js)                                      │
│   - 保存北向配置到 SQLite 数据库                            │
│   - 调用 xboard API                                         │
└──────┬──────────────────────────────────────────────────────┘
       │ HTTP POST /api/v2/configs/xbroker/xnorth
       │ Body: {"protocol": "xlinks", "target": "192.168.1.100:1883", ...}
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xboard - API App                                            │
│   api_app.cc::PostXnorth()                                  │
│   - 解析 HTTP 请求                                          │
│   - 验证参数                                                │
└──────┬──────────────────────────────────────────────────────┘
       │ 调用 North App 接口
       │ NorthApp::PostXnorth(&request, &response)
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xboard - North App                                          │
│   north_app.cc::PostXnorth()                                │
│   1. 查找北向插件配置                                        │
│      - pluginMgr_->GetNorthorConfByProtocolName()           │
│   2. 生成配置ID (MD5)                                        │
│   3. 查找或初始化 Northor 实例                              │
│      - findNorthByName() / initNorth()                      │
└──────┬──────────────────────────────────────────────────────┘
       │ 调用北向插件接口
       │ northor->UpdateOption(payload)
       ↓
┌─────────────────────────────────────────────────────────────┐
│ Northor (基类)                                              │
│   north_impl.cc::UpdateOption()                             │
│   - 将配置传递给具体的 Center                               │
│   - center->UpdateOption(option)                            │
└──────┬──────────────────────────────────────────────────────┘
       │ 调用 Center 的配置更新接口
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xlinksCenter (xlinks 插件的 Center)                        │
│   xlinks_center.cpp::UpdateOption()                         │
│   1. 停止旧客户端（如果存在）                               │
│      - stopClient(oldGuid)                                  │
│   2. 创建新的配置                                            │
│      - TransferOption(option, m_option)                     │
│   3. 创建或更新客户端                                        │
│      - m_clientMgr->AddClient(...)                          │
└──────┬──────────────────────────────────────────────────────┘
       │ 创建/更新 Client
       ↓
┌─────────────────────────────────────────────────────────────┐
│ xlinksClient (MQTT 客户端)                                  │
│   xlinks_client.cpp                                         │
│   - 初始化 MQTT 连接                                        │
│   - 订阅控制 Topic                                          │
│   - 启动数据推送                                             │
└─────────────────────────────────────────────────────────────┘
```

#### 关键代码解析

**1. North App 处理配置更新**

```cpp
// north_app.cc
int NorthApp::PostXnorth(const XnorthConfig* request, XnorthConfig* response) {
  // 1. 根据协议类型查找北向插件配置
  NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(request->payload().protocol());
  
  // 2. 生成配置ID（如果没有提供）
  if (request->payload().id().empty()) {
    auto md5Str = conf->name + request->payload().name() + request->payload().target();
    response->set_id(MD5(md5Str).toStr());
  }
  
  // 3. 查找或初始化 Northor 实例
  std::shared_ptr<Northor> northor = findNorthByName(conf->name);
  if (northor == nullptr) {
    initNorth(northor, conf);
    setNorthByName(conf->name, northor);
  }
  
  // 4. 更新北向插件配置
  ret = northor->UpdateOption(response->payload());
  
  // 5. 保存配置到数据库
  NorthOptionDBHelper::GetInstance()->GetOptionDB()->UpdateOption(response->id(), response->payload());
  
  return SUCCESS_X;
}
```

**2. xlinksCenter 更新配置**

```cpp
// xlinks_center.cpp
int xlinksCenter::UpdateOption(const XnorthOption& option) {
  // 1. 停止旧客户端（如果guid变更）
  if (!m_option || m_option->sGuid != option.guid()) {
    stopClient(m_option->sGuid);
  }
  
  // 2. 转换配置
  std::shared_ptr<TNorthOption> newOption = std::make_shared<TNorthOption>();
  TransferOption(option, newOption);
  m_option = newOption;
  
  // 3. 创建或更新客户端
  std::shared_ptr<xlinksClient> client = m_clientMgr->GetClient(newOption->sGuid);
  if (client == nullptr) {
    client = std::make_shared<xlinksClient>(newOption, m_spotValueQueue, m_eventQueue);
    m_clientMgr->AddClient(newOption->sGuid, client);
  }
  
  // 4. 启动客户端
  client->Start();
  
  return SUCCESS_X;
}
```

#### 配置刷新机制

**主动刷新接口**

```cpp
// north_app.cc
int NorthApp::PostXnorthRefresh(const XnorthID* request, Empty* response) {
  // 遍历所有北向配置
  for (auto& xop : northOpts) {
    NorthorConf* conf = pluginMgr_->GetNorthorConfByProtocolName(xop.protocol());
    std::shared_ptr<Northor> northor = findNorthByName(conf->name);
    
    if (northor) {
      // 调用北向插件的刷新接口
      northor->RefreshOption(xop);
    }
  }
  return SUCCESS_X;
}
```

**API 接口**

```http
POST http://127.0.0.1:6101/api/v2/configs/xbroker/xnorth/refresh
Body: {"id": "xxx"}  // 刷新指定北向配置，或不传id刷新所有
```

---

## 🔑 设备ID映射方案

### 映射需求分析

#### 问题背景

AU02 系统中存在两种设备标识：

1. **`resource_id`**（内部资源ID）
   - 格式：`"0_1"`、`"0_2"` 等
   - 来源：xboard 内部自动生成
   - 用途：xboard 内部管理设备和测点
   - 示例：`SpotValue.resource_id = "0_1_6"` → 设备`"0_1"`的测点`"6"`

2. **`device_id`**（设备编码）
   - 格式：`"PLC_001"`、`"Sensor_A"` 等
   - 来源：用户在 xweb 界面配置
   - 用途：对外接口（北向插件上报到云平台）
   - 存储：xweb 数据库的 `devices` 表

#### 映射需求

```
┌────────────────────────────────────────────────────────────────┐
│  为什么需要映射？                                              │
├────────────────────────────────────────────────────────────────┤
│                                                                │
│  1. xboard 内部使用 resource_id: "0_1"                        │
│     - SpotValue.resource_id = "0_1_6"                         │
│     - 采集、存储、控制都使用这个ID                             │
│                                                                │
│  2. 北向平台期望用户定义的 device_id: "PLC_001"               │
│     - JetLinks 消息: {"deviceId": "PLC_001"}                  │
│     - 用户在平台上看到的是 "PLC_001"，而不是 "0_1"            │
│                                                                │
│  3. 如果不做映射：                                             │
│     ❌ 北向上报的 deviceId 是 "0_1"                           │
│     ❌ 云平台无法识别设备（设备未在平台注册为 "0_1"）         │
│     ❌ 用户看到的设备名称是内部ID，不直观                     │
│                                                                │
│  4. 做了映射后：                                               │
│     ✅ 北向上报的 deviceId 是 "PLC_001"                       │
│     ✅ 云平台可以正确识别设备                                 │
│     ✅ 用户看到的是自己配置的设备名称                         │
│                                                                │
└────────────────────────────────────────────────────────────────┘
```

### 最佳实现方案

#### 方案架构

```
┌──────────────────────────────────────────────────────────────────┐
│               设备ID映射完整方案架构                              │
└──────────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│ 映射数据来源 (3个来源，按优先级)                            │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  来源1: 启动时全量加载 (主要)                               │
│  ┌────────────────────────────────────────────┐            │
│  │ xlinksCenter::Init()                       │            │
│  │   → LoadDeviceMapping()                    │            │
│  │   → HTTP GET /api/v3/xboard/device/list   │            │
│  │   → 解析 JSON，提取所有设备                │            │
│  │   → XlinksDeviceMapper::AddMapping()       │            │
│  └────────────────────────────────────────────┘            │
│  ✅ 优点: 启动即可用，数据完整                               │
│  ⚠️  缺点: 启动时需要等待 API 响应                           │
│                                                             │
│  来源2: 运行时增量更新 (次要)                               │
│  ┌────────────────────────────────────────────┐            │
│  │ xlinksCenter::RecvResource() [线程]       │            │
│  │   → 从共享内存读取设备更新通知              │            │
│  │   → 解析设备信息                            │            │
│  │   → XlinksDeviceMapper::AddMapping()       │            │
│  └────────────────────────────────────────────┘            │
│  ✅ 优点: 实时更新，支持动态添加/修改设备                     │
│  ⚠️  缺点: 需要 Collect App 通知机制支持                     │
│                                                             │
│  来源3: 配置文件静态加载 (备用)                             │
│  ┌────────────────────────────────────────────┐            │
│  │ xlinks/configs/device_mapping.json         │            │
│  │ {                                          │            │
│  │   "mappings": [                            │            │
│  │     {"resource_id": "0_1",                 │            │
│  │      "device_id": "PLC_001"},              │            │
│  │     ...                                    │            │
│  │   ]                                        │            │
│  │ }                                          │            │
│  └────────────────────────────────────────────┘            │
│  ✅ 优点: 简单可靠，不依赖其他服务                           │
│  ⚠️  缺点: 需要手动维护，不能动态更新                         │
│                                                             │
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│ 映射器架构 (XlinksDeviceMapper)                            │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  class XlinksDeviceMapper {                                │
│    // 单例模式                                              │
│    static XlinksDeviceMapper& GetInstance();               │
│                                                             │
│    // 添加/更新映射                                         │
│    void AddMapping(string resourceId, string deviceId);    │
│                                                             │
│    // 查询设备编码                                          │
│    string GetDeviceId(string resourceId);                  │
│                                                             │
│    // 清空所有映射                                          │
│    void Clear();                                           │
│                                                             │
│  private:                                                  │
│    unordered_map<string, string> m_mapping;                │
│    mutex m_mutex;  // 保护并发访问                         │
│  };                                                        │
│                                                             │
│  特性:                                                      │
│  ✅ 线程安全 (mutex 保护)                                   │
│  ✅ 单例模式 (全局唯一)                                     │
│  ✅ Fallback 机制 (映射不存在时返回 resourceId)            │
│                                                             │
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│ 使用流程                                                     │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  Step 1: 启动加载                                           │
│    xlinksCenter::Init()                                    │
│      → LoadDeviceMapping()                                 │
│      → API 返回设备列表                                     │
│      → for each device:                                    │
│          AddMapping("0_1", "PLC_001")                      │
│          AddMapping("0_2", "Sensor_A")                     │
│                                                             │
│  Step 2: 运行时使用                                         │
│    xlinksCenter::PushValue()                               │
│      → 解析 SpotValue.resource_id: "0_1_6"                 │
│      → resourceId = "0_1", propertyId = "6"                │
│      → deviceId = GetDeviceId("0_1")  // "PLC_001"         │
│      → 构建 JSON: {"deviceId": "PLC_001", ...}             │
│                                                             │
│  Step 3: 运行时更新                                         │
│    xlinksCenter::RecvResource()                            │
│      → 收到设备更新通知                                     │
│      → AddMapping("0_3", "NewDevice")                      │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

#### 推荐实现：方案1（启动时API加载） + 方案2（运行时增量更新）

### 实施步骤

#### 步骤1：实现启动时加载映射

**新增文件：`xlinks_device_mapper_loader.h`**

```cpp
#pragma once

#include <string>
#include <memory>
#include "xlinks_device_mapper.h"
#include "third_party/nlohmann_json-3.9.1/single_include/nlohmann/json.hpp"
#include "third_party/cinatra/include/cinatra.hpp"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

/**
 * @brief 设备ID映射加载器
 * 负责从各种数据源加载设备ID映射到 XlinksDeviceMapper
 */
class XlinksDeviceMapperLoader {
public:
  /**
   * @brief 从 xweb API 加载设备映射
   * @param xwebIp xweb 的 IP 地址（默认 127.0.0.1）
   * @param xwebPort xweb 的端口（默认 6500）
   * @return 成功加载的映射数量，失败返回 -1
   */
  static int LoadFromXwebAPI(const std::string& xwebIp = "127.0.0.1", 
                              int xwebPort = 6500) {
    std::string url = "http://" + xwebIp + ":" + std::to_string(xwebPort) + 
                      "/api/v3/xboard/device/list";
    
    Info("XlinksDeviceMapperLoader: Loading device mapping from API: {}", url);
    
    // 使用 cinatra HTTP Client 发送请求
    cinatra::client_factory::instance().new_client();
    auto client = cinatra::client_factory::instance().new_client();
    
    // 发送 GET 请求
    auto [ec, status, resp] = client->request(GET, url, 3);  // 3秒超时
    
    if (ec) {
      Error("XlinksDeviceMapperLoader: HTTP request failed: {}", ec.message());
      return -1;
    }
    
    if (status != 200) {
      Error("XlinksDeviceMapperLoader: HTTP status code: {}", status);
      return -1;
    }
    
    // 解析 JSON 响应
    try {
      auto json = nlohmann::json::parse(resp);
      
      // 检查响应格式
      if (!json.contains("success") || !json["success"].get<bool>()) {
        Error("XlinksDeviceMapperLoader: API returned failure");
        return -1;
      }
      
      if (!json.contains("data") || !json["data"].contains("boards")) {
        Error("XlinksDeviceMapperLoader: Invalid API response format");
        return -1;
      }
      
      // 遍历设备列表
      int count = 0;
      auto& boards = json["data"]["boards"];
      for (auto& board : boards) {
        // 提取 resource_id 和 device_id
        if (!board.contains("resource_id") || !board.contains("device_id")) {
          Warn("XlinksDeviceMapperLoader: Device missing required fields, skipping");
          continue;
        }
        
        std::string resourceId = board["resource_id"].get<std::string>();
        std::string deviceId = board["device_id"].get<std::string>();
        
        // 验证字段有效性
        if (resourceId.empty() || deviceId.empty()) {
          Warn("XlinksDeviceMapperLoader: Empty resourceId or deviceId, skipping");
          continue;
        }
        
        // 添加映射
        XlinksDeviceMapper::GetInstance().AddMapping(resourceId, deviceId);
        count++;
      }
      
      Info("XlinksDeviceMapperLoader: Loaded {} device mappings from API", count);
      return count;
      
    } catch (const std::exception& e) {
      Error("XlinksDeviceMapperLoader: JSON parsing failed: {}", e.what());
      return -1;
    }
  }
  
  /**
   * @brief 从配置文件加载设备映射
   * @param configPath 配置文件路径
   * @return 成功加载的映射数量，失败返回 -1
   */
  static int LoadFromConfigFile(const std::string& configPath) {
    Info("XlinksDeviceMapperLoader: Loading device mapping from file: {}", configPath);
    
    // 读取文件
    std::ifstream file(configPath);
    if (!file.is_open()) {
      Error("XlinksDeviceMapperLoader: Failed to open config file: {}", configPath);
      return -1;
    }
    
    // 解析 JSON
    try {
      nlohmann::json json;
      file >> json;
      
      if (!json.contains("mappings")) {
        Error("XlinksDeviceMapperLoader: Invalid config format, missing 'mappings' field");
        return -1;
      }
      
      // 遍历映射列表
      int count = 0;
      for (auto& mapping : json["mappings"]) {
        if (!mapping.contains("resource_id") || !mapping.contains("device_id")) {
          Warn("XlinksDeviceMapperLoader: Mapping missing required fields, skipping");
          continue;
        }
        
        std::string resourceId = mapping["resource_id"].get<std::string>();
        std::string deviceId = mapping["device_id"].get<std::string>();
        
        XlinksDeviceMapper::GetInstance().AddMapping(resourceId, deviceId);
        count++;
      }
      
      Info("XlinksDeviceMapperLoader: Loaded {} device mappings from file", count);
      return count;
      
    } catch (const std::exception& e) {
      Error("XlinksDeviceMapperLoader: Failed to parse config file: {}", e.what());
      return -1;
    }
  }
  
  /**
   * @brief 智能加载：优先尝试 API，失败则回退到配置文件
   * @param xwebIp xweb IP
   * @param xwebPort xweb Port
   * @param fallbackConfigPath 备用配置文件路径
   * @return 成功加载的映射数量
   */
  static int LoadWithFallback(const std::string& xwebIp = "127.0.0.1",
                               int xwebPort = 6500,
                               const std::string& fallbackConfigPath = "") {
    // 尝试从 API 加载
    int count = LoadFromXwebAPI(xwebIp, xwebPort);
    
    if (count > 0) {
      Info("XlinksDeviceMapperLoader: Successfully loaded {} mappings from API", count);
      return count;
    }
    
    // API 失败，尝试配置文件
    if (!fallbackConfigPath.empty()) {
      Warn("XlinksDeviceMapperLoader: API loading failed, trying config file...");
      count = LoadFromConfigFile(fallbackConfigPath);
      
      if (count > 0) {
        Info("XlinksDeviceMapperLoader: Successfully loaded {} mappings from config file", count);
        return count;
      }
    }
    
    Error("XlinksDeviceMapperLoader: Failed to load device mappings from all sources");
    return 0;
  }
};

} // namespace xboard
} // namespace xbrother
```

**修改 `xlinks_center.cpp`**

```cpp
#include "xlinks_device_mapper.h"
#include "xlinks_device_mapper_loader.h"

int xlinksCenter::Init(std::shared_ptr<IPlatform> pl) {
  // ... 原有初始化代码 ...
  
  // 加载设备ID映射
  Info("xlinksCenter: Loading device ID mappings...");
  int mappingCount = XlinksDeviceMapperLoader::LoadWithFallback(
    "127.0.0.1",  // xweb IP
    6500,         // xweb Port
    "@RUNPATH@/config/device_mapping.json"  // 备用配置文件
  );
  
  if (mappingCount > 0) {
    Info("xlinksCenter: Loaded {} device ID mappings successfully", mappingCount);
  } else {
    Warn("xlinksCenter: No device ID mappings loaded, will use resource_id as fallback");
  }
  
  // ... 原有初始化代码 ...
  
  return SUCCESS_X;
}
```

#### 步骤2：实现运行时增量更新

**修改 `xlinks_center.cpp` 的 `RecvResource()` 函数**

```cpp
void xlinksCenter::RecvResource() {
  pthread_setname_np(pthread_self(), "xlinks_res");
  
  Info("xlinksCenter: RecvResource thread started");
  
  while (m_runResource) {
    // 从共享内存读取资源更新通知
    // TODO: 实现共享内存读取逻辑
    // 当前简化实现：休眠等待
    std::this_thread::sleep_for(std::chrono::seconds(60));
    
    // 定期从 API 重新加载映射（作为增量更新的替代方案）
    int count = XlinksDeviceMapperLoader::LoadFromXwebAPI("127.0.0.1", 6500);
    if (count > 0) {
      Debug("xlinksCenter: Reloaded {} device ID mappings", count);
    }
  }
  
  Info("xlinksCenter: RecvResource thread stopped");
}
```

**或者实现真正的共享内存通知机制**

```cpp
void xlinksCenter::RecvResource() {
  pthread_setname_np(pthread_self(), "xlinks_res");
  
  Info("xlinksCenter: RecvResource thread started");
  
  // 初始化共享内存
  std::shared_ptr<IShm> shm = /* 获取共享内存实例 */;
  
  while (m_runResource) {
    // 从共享内存读取设备更新通知
    std::string data;
    bool hasData = shm->Read("resource_update", data);
    
    if (hasData) {
      try {
        // 解析设备信息
        auto json = nlohmann::json::parse(data);
        std::string resourceId = json["resource_id"].get<std::string>();
        std::string deviceId = json["device_id"].get<std::string>();
        
        // 更新映射
        XlinksDeviceMapper::GetInstance().AddMapping(resourceId, deviceId);
        Info("xlinksCenter: Updated device mapping: {} -> {}", resourceId, deviceId);
        
      } catch (const std::exception& e) {
        Error("xlinksCenter: Failed to parse resource update: {}", e.what());
      }
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  
  Info("xlinksCenter: RecvResource thread stopped");
}
```

#### 步骤3：创建备用配置文件

**新增文件：`xlinks/configs/device_mapping.json`**

```json
{
  "description": "设备ID映射配置文件（备用）",
  "version": "1.0",
  "mappings": [
    {
      "resource_id": "0_1",
      "device_id": "PLC_001",
      "description": "主控PLC"
    },
    {
      "resource_id": "0_2",
      "device_id": "Sensor_A",
      "description": "温度传感器A"
    },
    {
      "resource_id": "0_3",
      "device_id": "Sensor_B",
      "description": "压力传感器B"
    }
  ]
}
```

#### 步骤4：修改 xweb API（如果需要）

**检查 `xweb/xweb_server/configuration/device_config.cc`**

```cpp
// 当前代码（错误）
deviceObj.Set(XwebLabel::DEVICE_ID, device.m_sResourceId);  // ❌

// 应该修改为（正确）
deviceObj.Set(XwebLabel::DEVICE_ID, device.m_sDeviceId);    // ✅
```

**或者在 xlinks 中做兼容处理**

```cpp
// xlinks_device_mapper_loader.h
static int LoadFromXwebAPI(...) {
  // ...
  
  for (auto& board : boards) {
    std::string resourceId = board["resource_id"].get<std::string>();
    
    // 兼容处理：如果 device_id 字段为空或等于 resource_id，尝试使用 name 字段
    std::string deviceId;
    if (board.contains("device_id") && !board["device_id"].get<std::string>().empty()) {
      deviceId = board["device_id"].get<std::string>();
    } else if (board.contains("name")) {
      deviceId = board["name"].get<std::string>();
    } else {
      deviceId = resourceId;  // Fallback
    }
    
    XlinksDeviceMapper::GetInstance().AddMapping(resourceId, deviceId);
    count++;
  }
  
  // ...
}
```

#### 步骤5：更新 CMakeLists.txt

```cmake
# xlinks/CMakeLists.txt

target_sources(${TARGET_NAME} PRIVATE 
  ./xlinks_client.cpp 
  ./xlinks_client_mgr.cpp 
  ./xlinks_center.cpp
  ./interface.cpp
  ./xlinks_auth.cpp
  ./xlinks_topic.cpp
  ./xlinks_device_mapper.cpp
  # 新增：映射加载器（header-only，不需要 .cpp）
  ./xlinks_device_mapper_loader.h
  # ... 其他文件
)

# 链接 HTTP 客户端库（cinatra 已包含）
target_link_libraries(${TARGET_NAME} PRIVATE
  # ... 原有库
  cinatra  # ✅ 用于 HTTP 请求
)
```

---

## 📊 完整数据流示例

### 示例1：启动时加载映射

```
[xlinksCenter 启动]
  → Init()
  → LoadDeviceMapping()
  → HTTP GET http://127.0.0.1:6500/api/v3/xboard/device/list
  
[xweb API 响应]
  {
    "success": true,
    "data": {
      "boards": [
        {"resource_id": "0_1", "device_id": "PLC_001", "name": "主控PLC"},
        {"resource_id": "0_2", "device_id": "Sensor_A", "name": "温度传感器"}
      ]
    }
  }
  
[解析并加载]
  → XlinksDeviceMapper::AddMapping("0_1", "PLC_001")
  → XlinksDeviceMapper::AddMapping("0_2", "Sensor_A")
  
[日志输出]
  [I] XlinksDeviceMapper: Added/Updated mapping: 0_1 -> PLC_001
  [I] XlinksDeviceMapper: Added/Updated mapping: 0_2 -> Sensor_A
  [I] xlinksCenter: Loaded 2 device ID mappings successfully
```

### 示例2：运行时使用映射

```
[采集层 - Collect App]
  → 采集到数据
  → SpotValue {
      id: 6,
      resource_id: "0_1_6",    // 设备 0_1 的测点 6
      value: "100",
      time_ms: 1760584844000
    }
  
[数据流转]
  → Process App (IQueue)
  → North App
  → xlinksCenter::PushValue()
  
[xlinksCenter 处理]
  → 解析 resource_id: "0_1_6"
      resourceId = "0_1"      // 最后一个下划线之前
      propertyId = "6"        // 最后一个下划线之后
  
  → 查询映射
      deviceId = XlinksDeviceMapper::GetInstance().GetDeviceId("0_1")
      deviceId = "PLC_001"    // ✅ 从映射表获取
  
  → 构建 JetLinks 消息
      {
        "deviceId": "PLC_001",     // ✅ 使用映射后的 device_id
        "properties": {
          "6": "100"
        },
        "timestamp": 1760584844000
      }
  
  → 发送到 MQTT
      Topic: /jetlinks_gateway/gw001/child/PLC_001/properties/report
      Payload: {"deviceId":"PLC_001","properties":{"6":"100"},...}
  
[JetLinks 平台]
  → 接收消息
  → 识别设备: "PLC_001"   // ✅ 平台可以识别
  → 更新设备状态
```

### 示例3：运行时增量更新

```
[用户在 xweb 添加新设备]
  → 设备名称: "新PLC"
  → 设备编码: "PLC_002"
  → resource_id: "0_3" (自动生成)
  
[xweb → xboard]
  → POST /api/v3/xboard/device
  → Body: {"resource_id": ["0_3"]}
  
[Collect App]
  → PostDevice()
  → updateBoard("0_3")
  → addBoard() [新增设备]
  
[RecvResource 线程]
  → 检测到设备更新通知
  → 从共享内存或定期从 API 获取最新设备列表
  → 发现新设备: {"resource_id": "0_3", "device_id": "PLC_002"}
  → XlinksDeviceMapper::AddMapping("0_3", "PLC_002")
  
[日志输出]
  [I] xlinksCenter: Updated device mapping: 0_3 -> PLC_002
  
[之后采集到 0_3 的数据]
  → SpotValue.resource_id = "0_3_1"
  → 解析: resourceId = "0_3", propertyId = "1"
  → 查询映射: deviceId = "PLC_002"  // ✅ 新映射已加载
  → 构建消息: {"deviceId": "PLC_002", ...}
```

---

## 📝 实施检查清单

### 代码实现

- [ ] 创建 `xlinks_device_mapper_loader.h`
- [ ] 修改 `xlinks_center.cpp::Init()` 添加映射加载
- [ ] 修改 `xlinks_center.cpp::RecvResource()` 添加增量更新
- [ ] 创建 `xlinks/configs/device_mapping.json` 备用配置
- [ ] 更新 `CMakeLists.txt` 添加新文件
- [ ] 编译测试

### xweb API 检查

- [ ] 检查 `/api/v3/xboard/device/list` 是否返回 `device_id`
- [ ] 如果不是，修改 `device_config.cc` 中的代码
- [ ] 测试 API 返回的数据格式

### 测试验证

- [ ] 启动 xlinks 插件，检查日志中是否显示 "Loaded X device ID mappings"
- [ ] 查看 MQTT 消息，确认 `deviceId` 使用的是 `device_id` 而不是 `resource_id`
- [ ] 添加新设备，检查是否自动更新映射
- [ ] 监控日志，确保没有 "No mapping found" 警告

### 文档更新

- [ ] 更新 `设备编码映射说明.md`
- [ ] 创建 `配置更新与ID映射方案.md`（本文档）
- [ ] 更新 README

---

## ✅ 总结

### 配置更新流程总结

```
设备配置更新:
  xweb 前端 → xweb 后端 → API App → Collect App → Agent

北向配置更新:
  xweb 前端 → xweb 后端 → API App → North App → Northor → Center → Client
```

### ID映射方案总结

```
推荐方案: 启动时API加载 + 运行时增量更新

映射器: XlinksDeviceMapper (单例、线程安全)

数据来源优先级:
  1. xweb API (主要)
  2. 配置文件 (备用)
  3. 共享内存通知 (增量更新)

关键实现:
  1. XlinksDeviceMapperLoader::LoadWithFallback()
  2. xlinksCenter::Init() 加载映射
  3. xlinksCenter::RecvResource() 增量更新
  4. xlinksCenter::PushValue() 使用映射
```

### 下一步工作

1. **实现代码**：按照实施步骤完成代码实现
2. **检查 xweb API**：确认 API 返回正确的 `device_id`
3. **测试验证**：全面测试映射加载和使用
4. **性能优化**：如果设备数量很大，考虑优化加载策略

