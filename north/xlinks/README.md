# xlinks 物联网平台北向插件

## 📝 简介

xlinks 北向插件是 xboard 平台与 xlinks 物联网平台对接的通信组件，基于 MQTT 协议实现设备数据上报、事件上报和远程控制功能。

### 📖 快速导航

- 🗂️ **[项目索引](PROJECT_INDEX.md)** - 完整的文档和工具导航（入门必读）⭐⭐⭐⭐⭐
- 📚 **[技术文档](doc/README.md)** - 完整的技术文档（15 篇）
- 🛠️ **[工具脚本](scripts/README.md)** - 部署、打包、调试、测试脚本（7 个）
- 📦 **[配置文件](configs/)** - 插件配置和 UI 定义

### 主要特性

- ✅ **设备管理**: 支持设备上线/离线管理
- ✅ **属性上报**: 实时上报设备属性值（测点值）
- ✅ **事件上报**: 上报设备告警和事件
- ✅ **远程控制**: 接收平台下发的属性写入和功能调用指令
- ✅ **断点续传**: 网络断开期间数据缓存，恢复后自动补发
- ✅ **定时推送**: 可配置推送间隔，减少网络流量
- ✅ **多实例**: 支持同时连接多个 xlinks 平台实例
- ✅ **自动重连**: 连接断开后自动重连

---

## 🏗️ 架构设计

### 三层架构

```
┌─────────────────────────────────────────────┐
│         xlinksCenter (调度中心)              │
│  - 管理多个客户端实例                        │
│  - 从平台接收数据                            │
│  - 分发数据到各客户端                        │
└─────────────────────────────────────────────┘
                    ↓↑
┌─────────────────────────────────────────────┐
│       xlinksClientMgr (客户端管理器)         │
│  - CRUD 操作                                │
│  - 客户端生命周期管理                        │
└─────────────────────────────────────────────┘
                    ↓↑
┌─────────────────────────────────────────────┐
│         xlinksClient (客户端)               │
│  - MQTT 通信                                │
│  - 数据缓存队列                              │
│  - 断点续传                                  │
│  - 自动重连                                  │
└─────────────────────────────────────────────┘
```

### Topic 设计

| Topic | 类型 | 说明 |
|-------|------|------|
| `/xlinks-iot/{deviceId}/online` | 发布 | 设备上线消息 |
| `/xlinks-iot/{deviceId}/offline` | 发布 | 设备离线消息 |
| `/xlinks-iot/{deviceId}/properties/report` | 发布 | 属性上报 |
| `/xlinks-iot/{deviceId}/events/report` | 发布 | 事件上报 |
| `/xlinks-iot/{deviceId}/properties/read` | 订阅 | 属性读取（下行） |
| `/xlinks-iot/{deviceId}/properties/write` | 订阅 | 属性写入（下行） |
| `/xlinks-iot/{deviceId}/function/invoke` | 订阅 | 功能调用（下行） |

---

## 📦 安装部署

### 编译

```bash
# 进入构建目录
cd xboard.v2/build

# CMake 配置
cmake ..

# 编译 xlinks 插件
make xlinks_north -j4

# 查看生成的动态库
ls -lh north/libxlinks_north.so
```

### 打包

```bash
# 创建插件包目录
mkdir -p xlinks_north_v1.0.0/aarch64
mkdir -p xlinks_north_v1.0.0/x86_64

# 复制文件（以 aarch64 为例）
cp build/north/libxlinks_north.so xlinks_north_v1.0.0/aarch64/
cp xboard.v2/north/xlinks/configs/mainfest.json xlinks_north_v1.0.0/aarch64/
cp xboard.v2/north/xlinks/configs/uiSchema.json xlinks_north_v1.0.0/aarch64/
cp -r xboard.v2/north/xlinks/configs xlinks_north_v1.0.0/aarch64/

# 打包
tar -czf xlinks_north_v1.0.0.tar.gz xlinks_north_v1.0.0/
```

### 安装

通过 xboard Web 管理界面上传 `xlinks_north_v1.0.0.tar.gz` 插件包，系统会自动安装。

---

## ⚙️ 配置说明

### 配置参数

| 参数 | 类型 | 必填 | 默认值 | 说明 |
|------|------|------|--------|------|
| `name` | string | 是 | - | 实例名称 |
| `protocol` | string | 是 | xlinks | 协议类型（固定） |
| `target` | string | 是 | - | 服务器地址（IP:端口） |
| `guid` | string | 是 | - | 设备序列号（SN） |
| `breakpoint` | int | 否 | 0 | 断点续传（0:关闭, 1:开启） |
| `maxCache` | float | 否 | 100.0 | 最大缓存大小（MB） |
| `timingPush` | int | 否 | 0 | 定时推送（0:关闭, 1:开启） |
| `pushInterval` | int | 否 | 60 | 推送间隔（秒） |
| `keepAlive` | int | 否 | 60 | 心跳间隔（秒） |

### 配置示例

#### 示例1: 基础配置

```json
{
  "name": "xlinks北向实例1",
  "protocol": "xlinks",
  "target": "192.168.1.100:1883",
  "guid": "DEVICE_SN_001",
  "keepAlive": 60
}
```

#### 示例2: 启用断点续传

```json
{
  "name": "xlinks北向实例2",
  "protocol": "xlinks",
  "target": "iot.xlinks.com:1883",
  "guid": "DEVICE_SN_002",
  "breakpoint": 1,
  "maxCache": 500.0,
  "keepAlive": 60
}
```

#### 示例3: 启用定时推送

```json
{
  "name": "xlinks北向实例3",
  "protocol": "xlinks",
  "target": "192.168.1.200:1883",
  "guid": "DEVICE_SN_003",
  "timingPush": 1,
  "pushInterval": 300,
  "keepAlive": 60
}
```

---

## 📡 数据格式

### 属性上报

```json
{
  "timestamp": 1672531200000,
  "properties": [
    {
      "id": "Device01.AI01",
      "value": "123.45",
      "status": 0,
      "timestamp": 1672531200000
    },
    {
      "id": "Device01.AI02",
      "value": "67.89",
      "status": 0,
      "timestamp": 1672531200000
    }
  ]
}
```

### 事件上报

```json
{
  "eventId": "Alarm_001",
  "timestamp": 1672531200000,
  "data": {
    "level": 3,
    "message": "温度过高"
  }
}
```

### 设备上线

```json
{
  "deviceId": "DEVICE_SN_001",
  "timestamp": 1672531200000,
  "ip": "192.168.1.10"
}
```

---

## 🔧 使用指南

### 1. 添加北向实例

1. 登录 xboard Web 管理界面
2. 进入"北向配置"→"xlinks"
3. 点击"添加实例"
4. 填写配置参数
5. 点击"保存"

### 2. 查看状态

- **在线 (online)**: 已连接且设备已上线
- **已连接 (connected)**: MQTT 已连接，但设备未上线
- **离线 (offline)**: 未连接

### 3. 测试连接

点击"测试连接"按钮，检查与 xlinks 平台的连通性。

### 4. 查看日志

```bash
# 查看实时日志
tail -f /var/log/xboard.log | grep xlinks

# 查看错误日志
tail -f /var/log/xboard.log | grep -E "xlinks.*ERROR"
```

---

## 🐛 故障排查

### 问题1: 连接失败

**症状**: 状态显示为 "offline"

**排查步骤**:
1. 检查网络连通性
   ```bash
   ping <服务器IP>
   telnet <服务器IP> <端口>
   ```
2. 检查配置参数是否正确
3. 检查服务器防火墙规则
4. 查看日志错误信息

### 问题2: 数据未上报

**症状**: 设备在线，但平台未收到数据

**排查步骤**:
1. 检查设备序列号（guid）是否正确
2. 检查平台是否已创建对应设备
3. 查看日志中的 `mosquitto_publish` 错误
4. 检查 Topic 权限

### 问题3: 断点续传失败

**症状**: 网络恢复后数据未补发

**排查步骤**:
1. 检查 TF 卡是否插入（如果配置了断点续传）
2. 检查磁盘空间是否充足
   ```bash
   df -h
   ```
3. 检查缓存目录
   ```bash
   ls -lh /media/mmcblk0p1/breakCache/
   ls -lh /opt/data/breakCache/
   ```

---

## 🔐 安全建议

1. **使用加密连接**: 建议使用 TLS 加密的 MQTT 连接（端口 8883）
2. **配置用户名密码**: 在 mosquitto 中配置用户名和密码认证
3. **限制访问权限**: 使用防火墙限制只有授权 IP 可访问
4. **定期更新**: 及时更新插件到最新版本

---

## 📊 性能参数

| 指标 | 数值 |
|------|------|
| 最大推送速率 | 1000 条/秒 |
| 最大缓存队列 | 5 MB（可配置） |
| 重连间隔 | 5-60 秒（指数退避） |
| 心跳间隔 | 10-300 秒（可配置） |
| 最大缓存文件 | 100 MB |

---

## 🛠️ 开发指南

### 目录结构

```
xlinks/
├── xlinks_types.h          # 类型定义
├── xlinks_client.h         # 客户端头文件
├── xlinks_client.cpp       # 客户端实现
├── xlinks_client_mgr.h     # 管理器头文件
├── xlinks_client_mgr.cpp   # 管理器实现
├── xlinks_center.h         # 中心头文件
├── xlinks_center.cpp       # 中心实现
├── interface.cpp           # C API 接口
├── CMakeLists.txt          # 构建配置
├── configs/                # 配置文件目录
│   ├── config.json
│   ├── mainfest.json
│   ├── uiSchema.json
│   └── example.json
└── README.md               # 本文档
```

### 扩展开发

如需扩展功能，可修改以下文件：

- **添加新的数据类型**: 修改 `xlinks_client.cpp` 中的数据序列化部分
- **修改 Topic**: 修改 `xlinks_client.cpp` 中的 `InitTopic()` 方法
- **添加新的控制命令**: 修改 `xlinks_client.cpp` 中的 `OnMessage()` 回调

---

## 📄 许可证

Copyright © 2025 xbrother

---

## 📞 技术支持

- 📧 Email: support@xbrother.com
- 📱 Phone: 400-XXX-XXXX
- 🌐 Website: https://www.xbrother.com

---

**版本**: v1.0.0  
**更新日期**: 2025-01-14  
**作者**: xbrother 开发团队

