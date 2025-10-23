# xlinks 插件部署指南

## 📦 准备工作

### 环境要求
- **开发机**: Linux (用于编译)
- **目标设备**: ARM32 架构设备
- **MQTT Broker**: Mosquitto (用于测试)

### 工具依赖
```bash
# 开发机
sudo apt-get install cmake g++ git

# MQTT 测试工具
sudo apt-get install mosquitto mosquitto-clients
```

---

## 🔨 编译插件

### 1. 编译 xlinks
```bash
cd /home/xbrother/project-new/au02/xboard.v2/build
make xlinks_northor -j4
```

**输出位置**: `xboard.v2/dist/package/xlinks/libxlinks_northor.so`

---

## 📦 打包插件

### 使用标准打包脚本
```bash
cd /home/xbrother/project-new/au02/xboard.v2/north/xlinks
./scripts/打包工具/packer_xlinks.sh
```

**输出**: `xboard.v2/dist/package/xlinks/xlinks_1.0.0.tar`

### 打包内容
```
xlinks_1.0.0.tar
└── armv5/
    ├── libxlinks_northor.so    # 动态库
    ├── mainfest.json            # 插件元数据
    ├── uiSchema.json            # UI配置
    └── config.json              # 默认配置
```

---

## 🚀 部署到设备

### 1. 上传插件包
```bash
scp xboard.v2/dist/package/xlinks/xlinks_1.0.0.tar root@设备IP:/tmp/
```

### 2. 通过 Web 界面安装

#### 步骤
1. 访问设备 Web 界面: `http://设备IP:端口/`
2. 进入: **工程配置 → 北向连接 → 插件管理**
3. 点击 **导入插件**
4. 选择文件: `/tmp/xlinks_1.0.0.tar`
5. 等待导入完成

### 3. 创建实例

#### 配置参数
```
实例名称: xlinks-test
服务器地址: 开发机IP:1883  (例如: 192.168.33.240:1883)
设备序列号: AU02-001
断点续传: 开启
定时推送: 开启
推送间隔: 10 秒
心跳间隔: 60 秒
```

⚠️ **重要**: 服务器地址必须填写**开发机的实际IP**，不能是 `127.0.0.1`

### 4. 启用实例
勾选启用，保存配置

---

## ✅ 验证部署

### 1. 检查设备日志
```bash
ssh root@设备IP
journalctl -u xboard -f | grep xlinks
```

**预期看到**:
```
✅ [I] Starting client
✅ [I] Connecting to 192.168.33.240:1883
✅ [I] Connected successfully
✅ [I] Device online message sent
✅ [I] Subscribed to control topics
```

**不应看到**:
```
❌ [E] Init failed
❌ [E] Connect failed
```

### 2. 监控 MQTT 消息（开发机）
```bash
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/#' -v
```

**预期收到**:
```
✅ /xlinks-iot/AU02-001/online {...}
✅ /xlinks-iot/AU02-001/device/xxx/properties/report {...}
```

### 3. 检查网络连接
```bash
# 在开发机执行
sudo netstat -antp | grep 1883 | grep 设备IP
```

**预期看到**:
```
tcp  0  0 开发机IP:1883  设备IP:端口  ESTABLISHED
```

---

## 🔧 常见问题

### 问题 1: 无法连接到 MQTT

**症状**: 日志显示 `Connect failed`

**检查**:
1. MQTT 服务器地址是否正确（不能是 127.0.0.1）
2. 开发机 Mosquitto 是否运行
3. 网络是否连通
4. 防火墙是否阻止

**解决**:
```bash
# 检查 Mosquitto
sudo systemctl status mosquitto

# 检查网络
ping 开发机IP

# 修复 MQTT 地址
./scripts/部署工具/修复设备MQTT地址.sh 设备IP
```

---

### 问题 2: 频繁断开重连

**症状**: 
- 日志显示 `Disconnected, reason:7`
- 持续收到 online 消息

**原因**: 可能有多个实例冲突

**解决**:
```bash
# 检查多实例问题
./scripts/调试工具/检查多实例问题.sh 设备IP

# 删除多余实例（只保留一个）
```

---

### 问题 3: Init failed

**症状**: 日志显示 `Init failed`

**原因**: 使用了旧版本插件

**解决**: 
1. 确保编译了最新代码
2. 验证打包的 .so 文件是最新的
3. 重新上传并安装插件

```bash
./scripts/部署工具/验证部署.sh
```

---

## 📋 部署检查清单

### 编译阶段
- [ ] 代码已更新到最新
- [ ] 编译成功，无错误
- [ ] .so 文件已生成

### 打包阶段
- [ ] 打包脚本执行成功
- [ ] tar 包包含所有必需文件
- [ ] MD5 校验文件已生成

### 部署阶段
- [ ] 插件包已上传到设备
- [ ] 旧插件已删除（如有）
- [ ] 新插件导入成功
- [ ] 实例配置正确
- [ ] 服务器地址使用实际 IP
- [ ] 实例已启用

### 验证阶段
- [ ] 设备日志正常
- [ ] MQTT 连接建立
- [ ] 收到上线消息
- [ ] 收到属性上报
- [ ] 无错误日志

---

## 🎯 快速部署流程

```bash
# 1. 编译
cd /home/xbrother/project-new/au02/xboard.v2/build
make xlinks_northor -j4

# 2. 打包
cd ../north/xlinks
./scripts/打包工具/packer_xlinks.sh

# 3. 上传
scp ../../dist/package/xlinks/xlinks_1.0.0.tar root@设备IP:/tmp/

# 4. 通过 Web 界面安装和配置

# 5. 验证
./scripts/部署工具/验证部署.sh
```

---

## 🔗 相关文档

- [部署成功总结](部署成功总结.md) - 完整的部署历程和问题解决
- [MQTT调试环境搭建](../调试排错/MQTT调试环境搭建.md) - Mosquitto 配置
- [编译修复说明](../开发编译/编译修复说明.md) - 编译问题排查

---

## 📞 故障排查

遇到问题时：

1. **查看日志**: `journalctl -u xboard -f | grep xlinks`
2. **检查配置**: `./scripts/调试工具/检查设备配置.sh`
3. **检查多实例**: `./scripts/调试工具/检查多实例问题.sh 设备IP`
4. **测试 MQTT**: `./scripts/测试工具/simulate-Mosquitto.sh`

---

**部署指南更新时间**: 2025-10-15  
**插件版本**: xlinks 1.0.0  
**状态**: ✅ 已验证
