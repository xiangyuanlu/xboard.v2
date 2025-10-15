# xlinks 工具脚本

本目录包含 xlinks 插件的各类工具脚本。

---

## 📁 目录结构

```
scripts/
├── 部署工具/        # 部署和配置相关脚本
├── 打包工具/        # 编译和打包相关脚本
├── 调试工具/        # 问题诊断和检查脚本
└── 测试工具/        # 功能测试和模拟脚本
```

---

## 🚀 [部署工具](部署工具/)

### 修复设备MQTT地址.sh
**功能**: 自动修复设备上 xlinks 配置的 MQTT 服务器地址

**用法**:
```bash
./scripts/部署工具/修复设备MQTT地址.sh 设备IP [MQTT服务器地址]

# 示例
./scripts/部署工具/修复设备MQTT地址.sh 192.168.2.214
./scripts/部署工具/修复设备MQTT地址.sh 192.168.2.214 192.168.33.240:1883
```

**功能说明**:
- ✅ 自动连接到设备
- ✅ 备份数据库
- ✅ 修改 MQTT 服务器地址
- ✅ 重启 xboard 服务
- ✅ 验证修改结果

---

### 验证部署.sh
**功能**: 验证 xlinks 插件是否部署成功

**用法**:
```bash
./scripts/部署工具/验证部署.sh

# 交互式操作，可选择上传插件到设备
```

**验证内容**:
- ✅ 检查本地插件文件
- ✅ 验证源代码修改
- ✅ 对比 .so 文件 MD5
- ✅ 提供部署步骤说明
- ✅ 给出验证命令

---

## 📦 [打包工具](打包工具/)

### packer_xlinks.sh
**功能**: 标准打包脚本，生成发布包

**用法**:
```bash
cd /home/xbrother/project-new/au02/xboard.v2/north/xlinks
./scripts/打包工具/packer_xlinks.sh
```

**打包内容**:
- ✅ libxlinks_northor.so
- ✅ mainfest.json
- ✅ uiSchema.json
- ✅ config.json
- ✅ 按 armv5 目录结构打包
- ✅ 生成 .tar 文件和 MD5

**输出**: `dist/package/xlinks/xlinks_1.0.0.tar`

---

### package_xlinks.sh
**功能**: 简化的打包脚本（备用）

**用法**:
```bash
./scripts/打包工具/package_xlinks.sh
```

---

## 🐛 [调试工具](调试工具/)

### 检查多实例问题.sh
**功能**: 检查设备上是否有多个 xlinks 实例冲突

**用法**:
```bash
./scripts/调试工具/检查多实例问题.sh 设备IP

# 示例
./scripts/调试工具/检查多实例问题.sh 192.168.2.214
```

**检查内容**:
- ✅ 数据库中的配置记录数量
- ✅ 各配置的详细信息（ID、GUID、状态）
- ✅ 日志中的客户端实例
- ✅ 分析冲突原因
- ✅ 提供修复建议

**适用场景**:
- 频繁断开重连（reason:7）
- 持续收到 online 消息
- 多个客户端互相踢对方

---

### 检查设备配置.sh
**功能**: 检查设备上 xlinks 配置是否正确

**用法**:
```bash
./scripts/调试工具/检查设备配置.sh
```

**检查项**:
- ✅ xlinks 配置是否存在
- ✅ protocol 字段是否为 "xlinks"
- ✅ MQTT 服务器地址是否正确
- ✅ 实例是否启用
- ✅ 提供修复脚本

**输出**: 详细的检查结果和修复命令

---

## 🧪 [测试工具](测试工具/)

### simulate-Mosquitto.sh
**功能**: MQTT 模拟测试工具（交互式菜单）

**用法**:
```bash
./scripts/测试工具/simulate-Mosquitto.sh
```

**功能菜单**:
1. 监控所有 xlinks topic
2. 模拟网关上线
3. 模拟属性上报
4. 发送网关属性写入命令
5. 发送子设备属性写入命令
6. 连续测试（自动化）
7. 查看 Mosquitto 日志
8. 清空 Mosquitto 持久化数据

**适用场景**:
- 测试 xlinks 功能
- 模拟平台行为
- 调试 MQTT 通信
- 压力测试

---

## 📋 使用示例

### 场景 1: 首次部署
```bash
# 1. 验证本地插件
./scripts/部署工具/验证部署.sh

# 2. 上传并安装插件（通过 Web 界面）

# 3. 修复 MQTT 地址（如果需要）
./scripts/部署工具/修复设备MQTT地址.sh 192.168.2.214

# 4. 测试功能
./scripts/测试工具/simulate-Mosquitto.sh
```

---

### 场景 2: 排查连接问题
```bash
# 1. 检查配置
./scripts/调试工具/检查设备配置.sh

# 2. 检查多实例
./scripts/调试工具/检查多实例问题.sh 192.168.2.214

# 3. 修复 MQTT 地址
./scripts/部署工具/修复设备MQTT地址.sh 192.168.2.214
```

---

### 场景 3: 编译后重新打包
```bash
# 1. 编译
cd /home/xbrother/project-new/au02/xboard.v2/build
make xlinks_northor -j4

# 2. 打包
cd ../north/xlinks
./scripts/打包工具/packer_xlinks.sh

# 3. 验证
./scripts/部署工具/验证部署.sh
```

---

### 场景 4: 功能测试
```bash
# 启动测试工具
./scripts/测试工具/simulate-Mosquitto.sh

# 选择菜单选项进行测试
```

---

## ⚙️ 配置说明

### 默认配置
- **设备 IP**: 192.168.2.214
- **MQTT 服务器**: 192.168.33.240:1883
- **网关 ID**: AU02-001
- **子设备 ID**: device-001

### 修改配置
大部分脚本支持通过参数修改配置：
```bash
./script.sh 自定义设备IP 自定义MQTT地址
```

或直接编辑脚本文件中的变量：
```bash
DEVICE_IP="192.168.2.214"
MQTT_SERVER="192.168.33.240:1883"
GATEWAY_ID="AU02-001"
```

---

## 🔧 脚本依赖

### 系统工具
- `bash` - Shell 解释器
- `ssh` - 远程连接（部署和调试工具）
- `sqlite3` - 数据库查询（调试工具）
- `mosquitto_sub` / `mosquitto_pub` - MQTT 客户端（测试工具）
- `tar` - 打包工具
- `md5sum` - 校验工具

### 安装依赖
```bash
# Ubuntu/Debian
sudo apt-get install -y openssh-client sqlite3 mosquitto-clients

# CentOS/RHEL
sudo yum install -y openssh-clients sqlite mosquitto-clients
```

---

## 📝 脚本权限

所有脚本需要执行权限：
```bash
chmod +x scripts/*/*.sh
```

或一次性设置：
```bash
cd /home/xbrother/project-new/au02/xboard.v2/north/xlinks
find scripts/ -name "*.sh" -exec chmod +x {} \;
```

---

## 🔍 故障排查

### SSH 连接失败
```bash
# 测试连接
ssh root@192.168.2.214 "echo 'Connected'"

# 检查网络
ping 192.168.2.214

# 检查 SSH 服务
ssh -v root@192.168.2.214
```

### MQTT 工具不可用
```bash
# 检查安装
which mosquitto_sub mosquitto_pub

# 安装
sudo apt-get install mosquitto-clients
```

### 权限问题
```bash
# 给所有脚本添加执行权限
chmod +x scripts/*/*.sh
```

---

## 📚 相关文档

- [部署成功总结](../doc/快速开始/部署成功总结.md) - 完整部署指南
- [MQTT调试环境搭建](../doc/调试排错/MQTT调试环境搭建.md) - Mosquitto 配置
- [分析连接日志](../doc/调试排错/分析连接日志.md) - 日志分析方法

---

## 🎯 快速参考

| 需求 | 脚本 |
|------|------|
| 修改 MQTT 地址 | `部署工具/修复设备MQTT地址.sh` |
| 验证部署 | `部署工具/验证部署.sh` |
| 打包发布 | `打包工具/packer_xlinks.sh` |
| 检查多实例 | `调试工具/检查多实例问题.sh` |
| 检查配置 | `调试工具/检查设备配置.sh` |
| 测试功能 | `测试工具/simulate-Mosquitto.sh` |

---

## ✅ 脚本状态

| 脚本 | 状态 | 测试 |
|------|------|------|
| 修复设备MQTT地址.sh | ✅ 正常 | ✅ 已测试 |
| 验证部署.sh | ✅ 正常 | ✅ 已测试 |
| packer_xlinks.sh | ✅ 正常 | ✅ 已测试 |
| package_xlinks.sh | ✅ 正常 | ⚠️ 备用 |
| 检查多实例问题.sh | ✅ 正常 | ✅ 已测试 |
| 检查设备配置.sh | ✅ 正常 | ✅ 已测试 |
| simulate-Mosquitto.sh | ✅ 正常 | ✅ 已测试 |

---

**脚本目录更新时间**: 2025-10-15  
**维护者**: xbrother  
**状态**: ✅ 脚本已整理并分类完成

