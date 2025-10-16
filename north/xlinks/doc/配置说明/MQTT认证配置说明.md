# xlinks 插件 MQTT 认证配置说明

## 📋 目录

1. [认证机制概述](#认证机制概述)
2. [配置方式](#配置方式)
3. [实施步骤](#实施步骤)
4. [测试验证](#测试验证)

---

## 🔐 认证机制概述

### JetLinks 标准认证

根据 JetLinks 官方文档，MQTT 认证采用以下格式：

```
用户名: secureId|timestamp
密码: md5(secureId|timestamp|secureKey)
```

**参数说明**：
- `secureId`: 安全ID（在 JetLinks 平台配置）
- `secureKey`: 安全密钥（在 JetLinks 平台配置）
- `timestamp`: 当前时间戳（毫秒）
- `时间容差`: ±5分钟

### 简化配置（备用方案）

如果不需要动态认证，可以使用固定用户名密码：

```
用户名: 用户自定义
密码: 用户自定义
```

---

## ⚙️ 配置方式

### 方案1：JetLinks 标准认证（推荐）

在 Web 界面配置以下参数：

| 配置项 | 说明 | 示例 |
|--------|------|------|
| **安全ID (secureId)** | JetLinks 平台配置的安全ID | `jetlinks` |
| **安全密钥 (secureKey)** | JetLinks 平台配置的安全密钥 | `your_secret_key_here` |

插件会自动生成符合 JetLinks 标准的用户名和密码。

### 方案2：简化配置（兼容模式）

在 Web 界面配置以下参数：

| 配置项 | 说明 | 示例 |
|--------|------|------|
| **MQTT用户名 (username)** | MQTT Broker 的用户名 | `admin` |
| **MQTT密码 (password)** | MQTT Broker 的密码 | `password123` |

---

## 🛠️ 实施步骤

### 步骤1：更新 uiSchema.json

在 `xlinks/configs/uiSchema.json` 的 `schema.properties` 中添加认证字段：

```json
{
  "schema": {
    "properties": {
      // ... 现有字段 ...
      
      "authType": {
        "default": "jetlinks",
        "enum": ["jetlinks", "simple"],
        "enumNames": ["JetLinks标准认证", "简单用户名密码"],
        "title": "认证方式",
        "type": "string",
        "ui:widget": "RadioWidget"
      },
      
      // JetLinks 认证配置（当 authType == "jetlinks" 时显示）
      "secureId": {
        "default": "jetlinks",
        "title": "安全ID (secureId)",
        "type": "string",
        "ui:hidden": "{{rootFormData.authType === 'simple'}}",
        "ui:options": {
          "placeholder": "请输入JetLinks平台配置的安全ID"
        }
      },
      "secureKey": {
        "default": "",
        "title": "安全密钥 (secureKey)",
        "type": "string",
        "ui:hidden": "{{rootFormData.authType === 'simple'}}",
        "ui:options": {
          "placeholder": "请输入JetLinks平台配置的安全密钥"
        },
        "ui:widget": "PasswordWidget"
      },
      
      // 简单认证配置（当 authType == "simple" 时显示）
      "username": {
        "default": "",
        "title": "MQTT用户名",
        "type": "string",
        "ui:hidden": "{{rootFormData.authType === 'jetlinks'}}",
        "ui:options": {
          "placeholder": "请输入MQTT Broker的用户名"
        }
      },
      "password": {
        "default": "",
        "title": "MQTT密码",
        "type": "string",
        "ui:hidden": "{{rootFormData.authType === 'jetlinks'}}",
        "ui:options": {
          "placeholder": "请输入MQTT Broker的密码"
        },
        "ui:widget": "PasswordWidget"
      }
    },
    
    "required": [
      "name", "protocol", "productId", "target", "guid"
    ],
    
    "ui:order": [
      "name",
      "protocol",
      "productId",
      "target",
      "guid",
      "authType",
      "secureId",
      "secureKey",
      "username",
      "password",
      "breakpoint",
      "maxCache",
      "timingPush",
      "pushInterval",
      "keepAlive"
    ]
  }
}
```

### 步骤2：更新 xlinks_types.h

在 `TNorthOption` 结构体中添加认证字段：

```cpp
// xlinks_types.h
struct TNorthOption {
  // ... 现有字段 ...
  
  // 认证配置
  std::string sAuthType;      // 认证类型: "jetlinks" 或 "simple"
  std::string sSecureId;      // JetLinks 安全ID
  std::string sSecureKey;     // JetLinks 安全密钥
  std::string sUsername;      // MQTT 用户名（简单认证）
  std::string sPassword;      // MQTT 密码（简单认证）
  
  std::string ToString() const {
    return "id:" + sId + ",name:" + sName + ",target:" + sIp + ":" +
           std::to_string(port) + ",guid:" + sGuid + ",productId:" + sProductId +
           ",authType:" + sAuthType + ",username:" + 
           (sAuthType == "jetlinks" ? sSecureId : sUsername);
  }
};
```

### 步骤3：更新 xlinks_center.cpp 的 TransferOption

解析认证配置：

```cpp
// xlinks_center.cpp
int xlinksCenter::TransferOption(const XnorthOption& option,
                                  std::shared_ptr<TNorthOption> op) {
  // ... 现有代码 ...
  
  // 解析认证配置
  try {
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    
    // 认证类型（默认为 "jetlinks"）
    if (optionJson.contains("authType")) {
      op->sAuthType = optionJson["authType"].get<std::string>();
    } else {
      op->sAuthType = "jetlinks";  // 默认使用 JetLinks 认证
    }
    
    // JetLinks 认证配置
    if (optionJson.contains("secureId")) {
      op->sSecureId = optionJson["secureId"].get<std::string>();
    }
    if (optionJson.contains("secureKey")) {
      op->sSecureKey = optionJson["secureKey"].get<std::string>();
    }
    
    // 简单认证配置
    if (optionJson.contains("username")) {
      op->sUsername = optionJson["username"].get<std::string>();
    }
    if (optionJson.contains("password")) {
      op->sPassword = optionJson["password"].get<std::string>();
    }
    
  } catch (const std::exception& e) {
    Warn("Failed to parse option JSON: {}", e.what());
  }
  
  return SUCCESS_X;
}
```

### 步骤4：更新 xlinks_client.cpp 的 Connect

实现认证逻辑：

```cpp
// xlinks_client.cpp
bool xlinksClient::Connect() {
  if (m_isConnect) return true;

  // 获取本地IP
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp.empty()) {
    m_localIp = NorthUtil::getLocalIp();
  }

  // 根据认证类型设置用户名和密码
  std::string username;
  std::string password;
  
  if (m_option->sAuthType == "jetlinks" && !m_option->sSecureId.empty()) {
    // JetLinks 标准认证
    uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    
    username = m_option->sSecureId + "|" + std::to_string(timestamp);
    
    // 生成 MD5 密码
    std::string toHash = m_option->sSecureId + "|" + std::to_string(timestamp) + 
                         "|" + m_option->sSecureKey;
    password = XlinksAuth::GenerateMD5(toHash);
    
    Info("Using JetLinks authentication: secureId={}, timestamp={}", 
         m_option->sSecureId, timestamp);
    
  } else if (m_option->sAuthType == "simple" && !m_option->sUsername.empty()) {
    // 简单认证
    username = m_option->sUsername;
    password = m_option->sPassword;
    
    Info("Using simple authentication: username={}", username);
    
  } else {
    // 兼容旧版本：使用 guid 作为用户名
    username = m_option->sGuid;
    password = "";
    
    Warn("No authentication configured, using guid as username");
  }

  // 设置用户名和密码
  if (!username.empty()) {
    int rc = mosquitto_username_pw_set(m_mosq, username.c_str(), 
                                        password.empty() ? nullptr : password.c_str());
    if (rc != MOSQ_ERR_SUCCESS) {
      Error("mosquitto_username_pw_set failed: {}", mosquitto_strerror(rc));
      return false;
    }
  }

  // 异步连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(),
                                    m_option->port, m_option->keepAlive);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_connect_async failed: {}", mosquitto_strerror(rc));
    return false;
  }

  Info("Connecting to {}:{}, id:{}", m_option->sIp, m_option->port, m_option->sId);
  return true;
}
```

### 步骤5：更新 xlinks_auth.cpp

实现 MD5 哈希函数：

```cpp
// xlinks_auth.cpp
#include "xlinks_auth.h"
#include <openssl/md5.h>
#include <sstream>
#include <iomanip>

namespace xbrother {
namespace xboard {

std::string XlinksAuth::GenerateMD5(const std::string& input) {
  unsigned char digest[MD5_DIGEST_LENGTH];
  MD5((unsigned char*)input.c_str(), input.length(), digest);
  
  std::ostringstream oss;
  for (int i = 0; i < MD5_DIGEST_LENGTH; ++i) {
    oss << std::hex << std::setw(2) << std::setfill('0') 
        << static_cast<int>(digest[i]);
  }
  
  return oss.str();
}

std::string XlinksAuth::GenerateUsername(const std::string& secureId) {
  uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  
  return secureId + "|" + std::to_string(timestamp);
}

std::string XlinksAuth::GeneratePassword(const std::string& secureId,
                                          const std::string& secureKey) {
  uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now().time_since_epoch()).count();
  
  std::string toHash = secureId + "|" + std::to_string(timestamp) + "|" + secureKey;
  return GenerateMD5(toHash);
}

} // namespace xboard
} // namespace xbrother
```

---

## ✅ 测试验证

### 1. 编译测试

```bash
cd /home/xbrother/project-new/au02/AU02_BUILD
make arm32
```

### 2. 打包测试

```bash
cd xboard.v2/north
./packer.sh xlinks armv5
```

### 3. 部署测试

1. 上传 `xlinks_1.0.0.tar` 到设备
2. 在 Web 界面导入插件
3. 配置认证参数：
   - **认证方式**: 选择 "JetLinks标准认证" 或 "简单用户名密码"
   - **安全ID**: 输入 JetLinks 平台配置的 secureId（JetLinks模式）
   - **安全密钥**: 输入 JetLinks 平台配置的 secureKey（JetLinks模式）
   - **MQTT用户名**: 输入用户名（简单模式）
   - **MQTT密码**: 输入密码（简单模式）

### 4. 查看日志

```bash
tail -f /home/xbrother/data/log/xboard.log | grep xlinks
```

**期望输出**：
```
[I] Using JetLinks authentication: secureId=jetlinks, timestamp=1760584844000
[I] Connecting to 192.168.1.100:1883, id:xxx
[I] Connected to broker
```

---

## 📊 配置示例

### 示例1：JetLinks 标准认证

```json
{
  "name": "JetLinks网关",
  "protocol": "xlinks",
  "productId": "jetlinks_gateway",
  "target": "192.168.1.100:1883",
  "guid": "gateway001",
  "authType": "jetlinks",
  "secureId": "jetlinks",
  "secureKey": "your_secret_key_here",
  "breakpoint": 0,
  "timingPush": 0,
  "keepAlive": 60
}
```

### 示例2：简单用户名密码

```json
{
  "name": "MQTT测试",
  "protocol": "xlinks",
  "productId": "test_product",
  "target": "127.0.0.1:1883",
  "guid": "test_gateway",
  "authType": "simple",
  "username": "admin",
  "password": "password123",
  "breakpoint": 0,
  "timingPush": 0,
  "keepAlive": 60
}
```

### 示例3：无认证（兼容模式）

```json
{
  "name": "本地测试",
  "protocol": "xlinks",
  "productId": "local_test",
  "target": "127.0.0.1:1883",
  "guid": "local_gateway",
  "breakpoint": 0,
  "timingPush": 0,
  "keepAlive": 60
}
```

---

## ⚠️ 注意事项

1. **JetLinks 认证时间同步**
   - 设备时间必须与 JetLinks 平台时间同步
   - 时间容差为 ±5分钟
   - 如果认证失败，检查设备系统时间

2. **密码安全**
   - `secureKey` 和 `password` 字段在 Web 界面使用 `PasswordWidget` 隐藏显示
   - 密码存储在数据库中（未加密）
   - 建议定期更换密钥

3. **兼容性**
   - 如果配置中没有认证字段，插件会使用 `guid` 作为用户名（向后兼容）
   - 旧版本配置可以平滑升级

4. **MD5 依赖**
   - 需要 OpenSSL 库支持
   - 已在 `CMakeLists.txt` 中添加 `ssl` 和 `crypto` 依赖

---

## 🔧 故障排查

### 问题1：MQTT 连接失败

**症状**：
```
[E] mosquitto_connect_async failed: Connection refused
```

**解决方案**：
- 检查 MQTT Broker 是否启动
- 检查 IP 和端口配置是否正确
- 检查防火墙设置

### 问题2：认证失败

**症状**：
```
[E] Disconnected, reason:5 (Connection Refused: not authorised)
```

**解决方案**：
- 检查用户名和密码是否正确
- JetLinks 模式：检查 secureId 和 secureKey 是否正确
- JetLinks 模式：检查设备时间是否同步
- 简单模式：检查 MQTT Broker 的用户配置

### 问题3：时间同步问题

**症状**：
```
[E] Disconnected, reason:5 (JetLinks timestamp out of range)
```

**解决方案**：
```bash
# 查看设备时间
date

# 同步系统时间（需要网络）
ntpdate -u ntp.aliyun.com

# 或手动设置时间
date -s "2025-10-16 14:30:00"
```

---

## 📚 相关文档

- `JetLinks-MQTT-设备接入规范文档.md` - JetLinks 官方协议文档
- `配置更新与ID映射方案.md` - 配置更新流程说明
- `xboard数据流转架构.md` - 数据流转架构说明

---

## ✅ 总结

### 配置方式对比

| 认证方式 | 优点 | 缺点 | 使用场景 |
|---------|------|------|---------|
| **JetLinks标准** | • 动态认证<br>• 更安全<br>• 符合JetLinks标准 | • 需要时间同步<br>• 配置稍复杂 | 生产环境，JetLinks平台 |
| **简单用户名密码** | • 配置简单<br>• 无时间要求 | • 固定密码<br>• 安全性较低 | 测试环境，其他MQTT平台 |
| **无认证（兼容）** | • 最简单 | • 无安全性 | 本地调试 |

### 推荐配置

- **生产环境**: 使用 JetLinks 标准认证
- **测试环境**: 使用简单用户名密码
- **开发调试**: 可以不配置认证（如果 Broker 允许）

---

**当前状态**：文档已完成，待实施代码修改。

