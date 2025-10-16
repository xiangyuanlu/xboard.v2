# xlinks 北向插件

**版本**: 1.0.0 (JetLinks 标准实现)  
**协议**: JetLinks MQTT 官方协议  
**平台**: AU02 边缘计算平台  
**最后更新**: 2025-10-16  

---

## 📖 简介

xlinks 是一个基于 **JetLinks 官方 MQTT 协议**的北向插件，用于 AU02 边缘计算平台。它实现了网关和子设备的数据上报、属性读写、事件上报等功能，完全符合 JetLinks 1.10.0+ 的协议规范。

### 主要特性

- ✅ **标准 JetLinks Topic 格式**: `/{productId}/{deviceId}/...`
- ✅ **网关模式**: 支持网关设备自身和多个子设备
- ✅ **属性管理**: 属性上报、属性读取、属性写入
- ✅ **事件上报**: 支持设备事件上报
- ✅ **断点续传**: 网络断开时缓存数据，恢复后继续上报
- ✅ **定时推送**: 可配置数据上报间隔
- ✅ **MD5 认证**: 支持 JetLinks 标准认证（基础框架）

---

## 🚀 快速开始

### 1. 部署插件

详见 [快速部署指南](doc/快速开始/DEPLOY.md)

```bash
# 1. 编译插件
cd /home/xbrother/project-new/au02/xboard.v2/build
make xlinks_northor

# 2. 打包插件
cd /home/xbrother/project-new/au02/xboard.v2/north
./packer.sh xlinks armv5

# 3. 上传到设备
scp dist/package/xlinks/xlinks_1.0.0.tar root@<设备IP>:/tmp/

# 4. Web 界面导入并配置
```

### 2. 配置说明

| 配置项 | 说明 | 示例 |
|--------|------|------|
| 实例名称 | 自定义实例名称 | xlinks_test |
| **产品ID** | JetLinks 平台的产品ID | jetlinks_gateway |
| 服务器地址 | MQTT Broker 地址 | 192.168.1.100:1883 |
| 设备序列号 | 网关设备ID (deviceId) | gateway001 |
| 断点续传 | 是否启用断点续传 | 开启/关闭 |
| 定时推送 | 是否启用定时推送 | 开启/关闭 |
| 推送间隔 | 数据推送间隔（秒） | 60 |
| 心跳间隔 | MQTT 心跳间隔（秒） | 60 |

---

## 📊 Topic 格式

### 网关 Topic

| 功能 | Topic 格式 |
|------|-----------|
| 上线 | `/{productId}/{deviceId}/online` |
| 离线 | `/{productId}/{deviceId}/offline` |
| 属性上报 | `/{productId}/{deviceId}/properties/report` |
| 属性读取 | `/{productId}/{deviceId}/properties/read` |
| 属性写入 | `/{productId}/{deviceId}/properties/write` |
| 事件上报 | `/{productId}/{deviceId}/event/{eventId}` |

### 子设备 Topic

| 功能 | Topic 格式 |
|------|-----------|
| 连接 | `/{productId}/{deviceId}/child/{childId}/connected` |
| 断开 | `/{productId}/{deviceId}/child/{childId}/disconnect` |
| 属性上报 | `/{productId}/{deviceId}/child/{childId}/properties/report` |
| 属性读取 | `/{productId}/{deviceId}/child/{childId}/properties/read` |
| 属性写入 | `/{productId}/{deviceId}/child/{childId}/properties/write` |
| 事件上报 | `/{productId}/{deviceId}/child/{childId}/event/{eventId}` |

### Topic 示例

```
productId = jetlinks_gateway
deviceId = gw001
childId = sensor01

网关上线: /jetlinks_gateway/gw001/online
子设备属性上报: /jetlinks_gateway/gw001/child/sensor01/properties/report
```

---

## 🏗️ 架构设计

```
┌─────────────────────────────────────────────────┐
│                 xlinksCenter                    │
│  - 核心调度                                     │
│  - 消息队列管理                                 │
│  - 客户端管理                                   │
└────────────┬────────────────────────────────────┘
             │
             ├─ xlinksClientMgr
             │   - 多实例管理
             │   - 配置管理
             │
             └─ xlinksClient (多实例)
                 ├─ MQTT 连接
                 ├─ Topic 管理 (XlinksTopic)
                 ├─ 认证模块 (XlinksAuth)
                 ├─ 消息处理
                 │   ├─ 属性读写
                 │   ├─ 事件上报
                 │   └─ 数据上报
                 └─ 数据队列
                     ├─ SpotValue 队列
                     ├─ Event 队列
                     └─ Resource 队列
```

详见 [线程架构详解](doc/架构设计/xlinks线程架构详解.md)

---

## 📚 文档

### 核心文档

- **[部署指南](doc/快速开始/DEPLOY.md)** - 快速部署和配置
- **[JetLinks 协议规范](doc/API文档/JetLinks-MQTT-设备接入规范文档.md)** - 官方协议文档
- **[协议对比分析](doc/API文档/协议对比分析.md)** - 实现与规范对比
- **[线程架构详解](doc/架构设计/xlinks线程架构详解.md)** - 代码架构说明

### 开发文档

- **[重构实施计划](doc/开发编译/重构实施计划.md)** - 8 阶段重构计划
- **[阶段1完成总结](doc/开发编译/阶段1-Topic重构完成总结.md)** - Topic 重构详情
- **[清理兼容模式总结](doc/开发编译/清理兼容模式-完成总结.md)** - 标准化过程

### 脚本工具

- **[脚本工具](scripts/README.md)** - 打包、部署、调试脚本

---

## 🔧 编译

### 前置条件

- CMake >= 3.10
- GCC >= 7.5
- libmosquitto (MQTT 客户端库)
- openssl (MD5 认证)
- protobuf (数据序列化)
- nlohmann_json (JSON 处理)

### 编译步骤

```bash
# 1. 进入构建目录
cd /home/xbrother/project-new/au02/xboard.v2/build

# 2. 编译 xlinks
make xlinks_northor

# 3. 检查输出
ls -lh dist/package/xlinks/libxlinks_northor.so
```

### 交叉编译 (ARM32)

```bash
# 1. 进入 AU02_BUILD
cd /home/xbrother/project-new/au02/AU02_BUILD

# 2. 编译 ARM32
make arm32

# 3. 进入 xboard.v2 编译 xlinks
cd ../xboard.v2/build
make xlinks_northor
```

---

## 📦 打包

使用标准 packer.sh:

```bash
cd /home/xbrother/project-new/au02/xboard.v2/north
./packer.sh xlinks armv5
```

输出: `dist/package/xlinks/xlinks_1.0.0.tar`

包结构:
```
xlinks_1.0.0.tar
└── armv5/
    ├── libxlinks_northor.so    # 插件动态库
    ├── mainfest.json           # 插件元信息
    ├── uiSchema.json           # UI 配置
    └── config.json             # 配置文件
```

---

## 🧪 测试

### 本地 MQTT 测试

```bash
# 1. 启动 Mosquitto
mosquitto -v -p 1883

# 2. 订阅所有 Topic
mosquitto_sub -h 127.0.0.1 -t "/#" -v

# 3. 启动 xlinks 插件并观察消息
```

### 与 JetLinks 平台对接

1. 在 JetLinks 平台创建产品和设备
2. 记录产品ID和设备ID
3. 配置 xlinks 插件
4. 启动并验证数据上报

---

## 📈 开发进度

### ✅ 已完成 (3/9)

- [x] 阶段0: 准备工作 - 模块化设计
- [x] 阶段1: Topic 格式重构
- [x] 清理兼容模式

### 🔄 进行中 (1/9)

- [ ] 阶段2: MD5 认证机制

### ⏳ 待实现 (5/9)

- [ ] 阶段3: 状态检查回复
- [ ] 阶段4: 定时心跳（5秒）
- [ ] 阶段5: 子设备适配
- [ ] 阶段6: 子设备心跳
- [ ] 阶段7: 配置集成
- [ ] 阶段8: 测试优化

**总进度**: 33% (3/9)

---

## 🐛 故障排查

### 常见问题

1. **插件不连接**
   - 检查 MQTT 服务器地址和端口
   - 检查网络连通性
   - 查看日志: `/xbrother/data/log/`

2. **数据不上报**
   - 检查 Topic 订阅是否正常
   - 检查 productId 配置是否正确
   - 验证 deviceId 格式

3. **子设备数据不上报**
   - 检查子设备 Topic 格式
   - 确认使用 `/child/` 路径
   - 查看调试日志

### 日志位置

- 系统日志: `/xbrother/data/log/`
- 插件日志: 通过 Web 界面查看

---

## 🤝 贡献

欢迎提交 Issue 和 Pull Request！

---

## 📄 许可证

[根据项目许可证]

---

## 📞 联系方式

- **维护团队**: xbrother 开发团队
- **版本**: 1.0.0
- **最后更新**: 2025-10-16

---

## 🔗 相关链接

- [JetLinks 官方文档](https://doc.jetlinks.cn/)
- [AU02 平台文档](../../README.md)
- [MQTT 协议规范](https://mqtt.org/)

---

**注意**: 本插件基于 JetLinks 官方 MQTT 协议实现，不向后兼容旧的自定义格式。
