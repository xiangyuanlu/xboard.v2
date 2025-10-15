# MQTT 调试环境搭建指南

## 📦 推荐方案: Mosquitto

**Mosquitto** 是最流行的开源 MQTT broker，适合开发调试：
- ✅ 轻量级，资源占用少
- ✅ 易于安装和配置
- ✅ 完善的命令行工具
- ✅ 支持 MQTT 3.1/3.1.1/5.0
- ✅ 开源免费

---

## 🚀 快速安装

### Ubuntu/Debian

```bash
# 安装 Mosquitto broker 和客户端工具
sudo apt-get update
sudo apt-get install -y mosquitto mosquitto-clients

# 启动服务
sudo systemctl start mosquitto
sudo systemctl enable mosquitto

# 检查状态
sudo systemctl status mosquitto
```

### CentOS/RHEL

```bash
# 安装 EPEL 源
sudo yum install -y epel-release

# 安装 Mosquitto
sudo yum install -y mosquitto mosquitto-clients

# 启动服务
sudo systemctl start mosquitto
sudo systemctl enable mosquitto
```

### Docker（最简单）

```bash
# 运行 Mosquitto 容器
docker run -d \
  --name mosquitto \
  -p 1883:1883 \
  -p 9001:9001 \
  eclipse-mosquitto:latest

# 查看日志
docker logs -f mosquitto
```

### 手动编译

```bash
# 下载源码
wget https://mosquitto.org/files/source/mosquitto-2.0.18.tar.gz
tar xzf mosquitto-2.0.18.tar.gz
cd mosquitto-2.0.18

# 编译安装
make
sudo make install

# 创建配置目录
sudo mkdir -p /etc/mosquitto
sudo mkdir -p /var/lib/mosquitto
sudo mkdir -p /var/log/mosquitto
```

---

## ⚙️ 基本配置

### 1. 创建配置文件

```bash
sudo vi /etc/mosquitto/mosquitto.conf
```

### 2. 基础配置（匿名访问，适合开发）

```conf
# mosquitto.conf - 开发环境配置

# ======================
# 基本配置
# ======================
# 监听端口
listener 1883
protocol mqtt

# 允许匿名访问（生产环境不推荐）
allow_anonymous true

# ======================
# 日志配置
# ======================
log_dest file /var/log/mosquitto/mosquitto.log
log_dest stdout
log_type all
log_timestamp true

# ======================
# 持久化配置
# ======================
persistence true
persistence_location /var/lib/mosquitto/

# ======================
# 性能配置
# ======================
max_connections 1000
max_queued_messages 1000
message_size_limit 0
```

### 3. 生产环境配置（带认证）

```conf
# mosquitto.conf - 生产环境配置

listener 1883
protocol mqtt

# 关闭匿名访问
allow_anonymous false

# 密码文件
password_file /etc/mosquitto/passwd

# ACL 访问控制
acl_file /etc/mosquitto/acl

log_dest file /var/log/mosquitto/mosquitto.log
log_type all
log_timestamp true

persistence true
persistence_location /var/lib/mosquitto/
```

创建用户：

```bash
# 创建密码文件
sudo mosquitto_passwd -c /etc/mosquitto/passwd xlinks_user

# 添加更多用户（不使用 -c 参数）
sudo mosquitto_passwd /etc/mosquitto/passwd another_user
```

创建 ACL 规则：

```bash
sudo vi /etc/mosquitto/acl
```

```conf
# ACL 配置示例

# xlinks_user 可以访问所有 /xlinks-iot/ 开头的 topic
user xlinks_user
topic readwrite /xlinks-iot/#

# admin 用户可以访问所有 topic
user admin
topic readwrite #
```

### 4. 重启服务

```bash
sudo systemctl restart mosquitto

# 查看日志
sudo tail -f /var/log/mosquitto/mosquitto.log
```

---

## 🧪 测试工具

### 1. 命令行工具测试

#### 订阅消息（开一个终端）

```bash
# 订阅所有 topic
mosquitto_sub -h localhost -p 1883 -t '#' -v

# 订阅 xlinks 相关 topic
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/#' -v

# 带用户名密码
mosquitto_sub -h localhost -p 1883 -t '#' -v -u xlinks_user -P your_password
```

#### 发布消息（开另一个终端）

```bash
# 发布测试消息
mosquitto_pub -h localhost -p 1883 \
  -t '/xlinks-iot/AU02-001/online' \
  -m '{"deviceId":"AU02-001","timestamp":1729070400}'

# 发布属性数据
mosquitto_pub -h localhost -p 1883 \
  -t '/xlinks-iot/AU02-001/properties/report' \
  -m '{"deviceId":"AU02-001","properties":{"temperature":25.5,"humidity":60},"timestamp":1729070400}'

# 带用户名密码
mosquitto_pub -h localhost -p 1883 \
  -t '/xlinks-iot/AU02-001/online' \
  -m '{"deviceId":"AU02-001"}' \
  -u xlinks_user -P your_password
```

### 2. MQTT 客户端工具（图形界面）

#### MQTT.fx（跨平台）

```bash
# 下载地址
https://mqttfx.jensd.de/index.php/download

# 特点
- ✅ 图形界面友好
- ✅ 支持多连接
- ✅ 支持 SSL/TLS
- ✅ 消息历史记录
```

#### MQTT Explorer（推荐）

```bash
# 下载地址
http://mqtt-explorer.com/

# 特点
- ✅ 可视化 topic 树形结构
- ✅ 实时监控消息
- ✅ 支持搜索和过滤
- ✅ 跨平台（Windows/Linux/macOS）
```

#### MQTTX（现代化工具）

```bash
# 下载地址
https://mqttx.app/

# 特点
- ✅ 现代化 UI
- ✅ 支持 MQTT 5.0
- ✅ 脚本自动化
- ✅ 跨平台
```

### 3. 在线测试工具

```
HiveMQ WebSocket Client
https://www.hivemq.com/demos/websocket-client/

特点:
- ✅ 无需安装
- ✅ 支持 WebSocket
- ✅ 快速测试
```

---

## 🔧 与 xlinks 插件集成测试

### 1. 配置 xlinks 连接本地 Mosquitto

在 xboard Web 界面配置：

```
实例名称: xlinks-test
服务器地址: 127.0.0.1:1883
设备序列号: AU02-001
断点续传: 开启
定时推送: 开启
推送间隔: 10 秒
心跳间隔: 60 秒
```

### 2. 启动订阅监控（终端 1）

```bash
#!/bin/bash
# 监控所有 xlinks topic

echo "开始监控 xlinks topic..."
echo "================================"

mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/#' -v | while read line; do
    timestamp=$(date '+%Y-%m-%d %H:%M:%S')
    echo "[$timestamp] $line"
done
```

保存为 `monitor_xlinks.sh` 并执行：

```bash
chmod +x monitor_xlinks.sh
./monitor_xlinks.sh
```

### 3. 模拟平台下发控制命令（终端 2）

```bash
#!/bin/bash
# 模拟属性写入命令

GATEWAY_ID="AU02-001"
DEVICE_ID="device-001"
MESSAGE_ID=$(date +%s)

# 网关属性写入
mosquitto_pub -h localhost -p 1883 \
  -t "/xlinks-iot/${GATEWAY_ID}/properties/write" \
  -m '{
    "messageId": "'$MESSAGE_ID'",
    "deviceId": "'$GATEWAY_ID'",
    "properties": {
        "output1": "1",
        "output2": "0"
    }
  }'

echo "已发送网关属性写入命令，messageId: $MESSAGE_ID"

# 子设备属性写入
mosquitto_pub -h localhost -p 1883 \
  -t "/xlinks-iot/${GATEWAY_ID}/device/${DEVICE_ID}/properties/write" \
  -m '{
    "messageId": "'$MESSAGE_ID'",
    "deviceId": "'$DEVICE_ID'",
    "properties": {
        "temperature": "25.5",
        "humidity": "60"
    }
  }'

echo "已发送子设备属性写入命令，messageId: $MESSAGE_ID"
```

### 4. 观察 xlinks 响应（终端 1）

期望看到：

```
[2025-10-15 15:30:00] /xlinks-iot/AU02-001/online {"deviceId":"AU02-001","timestamp":1729070400}
[2025-10-15 15:30:10] /xlinks-iot/AU02-001/properties/report {"deviceId":"AU02-001","properties":{...}}
[2025-10-15 15:30:15] /xlinks-iot/AU02-001/properties/write/reply {"messageId":"1729070415","success":true,...}
```

### 5. 检查 xboard 日志（终端 3）

```bash
ssh root@设备IP
journalctl -u xboard -f | grep xlinks
```

---

## 📊 常用调试场景

### 场景 1: 测试设备上线

```bash
# 订阅上线 topic
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/+/online' -v

# 等待 xlinks 发布上线消息
# 预期: /xlinks-iot/AU02-001/online {"deviceId":"AU02-001","timestamp":...}
```

### 场景 2: 测试属性上报

```bash
# 订阅属性上报 topic
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/+/properties/report' -v

# 在 xboard 中触发数据采集
# 预期: 每隔推送间隔（如 10 秒）收到一次数据
```

### 场景 3: 测试属性写入

```bash
# 终端 1: 订阅写入响应
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/+/properties/write/reply' -v

# 终端 2: 发送写入命令
mosquitto_pub -h localhost -p 1883 \
  -t '/xlinks-iot/AU02-001/properties/write' \
  -m '{"messageId":"123","deviceId":"AU02-001","properties":{"output1":"1"}}'

# 预期: 终端 1 收到响应
# /xlinks-iot/AU02-001/properties/write/reply {"messageId":"123","success":true,...}
```

### 场景 4: 测试子设备

```bash
# 订阅子设备 topic
mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/+/device/+/#' -v

# 预期: 收到子设备的属性上报和控制响应
```

### 场景 5: 压力测试

```bash
#!/bin/bash
# 模拟高频写入

for i in {1..100}; do
    mosquitto_pub -h localhost -p 1883 \
      -t "/xlinks-iot/AU02-001/properties/write" \
      -m '{"messageId":"'$i'","deviceId":"AU02-001","properties":{"test":"'$i'"}}'
    echo "发送第 $i 条消息"
    sleep 0.1
done
```

---

## 🐛 常见问题

### 1. 连接被拒绝（Connection refused）

```bash
# 检查 Mosquitto 是否运行
sudo systemctl status mosquitto

# 检查端口是否监听
sudo netstat -tlnp | grep 1883

# 检查防火墙
sudo ufw status
sudo ufw allow 1883/tcp
```

### 2. 认证失败

```bash
# 检查用户名密码是否正确
mosquitto_pub -h localhost -p 1883 -t test -m "test" -u xlinks_user -P your_password -d

# 检查密码文件
sudo cat /etc/mosquitto/passwd

# 重置密码
sudo mosquitto_passwd /etc/mosquitto/passwd xlinks_user
```

### 3. 无法接收消息

```bash
# 检查 topic 订阅是否正确
mosquitto_sub -h localhost -p 1883 -t '#' -v -d

# 检查 ACL 配置
sudo cat /etc/mosquitto/acl
```

### 4. 消息丢失

```bash
# 检查 QoS 设置
mosquitto_pub -h localhost -p 1883 -t test -m "test" -q 1

# 检查持久化配置
grep persistence /etc/mosquitto/mosquitto.conf
```

---

## 📚 其他 MQTT Broker 选项

### EMQX（企业级）

```bash
# Docker 运行
docker run -d --name emqx \
  -p 1883:1883 \
  -p 8083:8083 \
  -p 8084:8084 \
  -p 8883:8883 \
  -p 18083:18083 \
  emqx/emqx:latest

# Web 管理界面
http://localhost:18083
默认用户名: admin
默认密码: public

# 特点
- ✅ 高性能（百万级并发）
- ✅ Web 管理界面
- ✅ 规则引擎
- ✅ 支持 MQTT 5.0
```

### VerneMQ（高性能）

```bash
# Docker 运行
docker run -d --name vernemq \
  -p 1883:1883 \
  -e "DOCKER_VERNEMQ_ACCEPT_EULA=yes" \
  vernemq/vernemq

# 特点
- ✅ 高性能
- ✅ 集群支持
- ✅ 可扩展
```

### HiveMQ（商业）

```bash
# 免费版本（社区版）
docker run -d --name hivemq \
  -p 1883:1883 \
  -p 8080:8080 \
  hivemq/hivemq-ce:latest

# Web 管理界面
http://localhost:8080

# 特点
- ✅ 企业级稳定性
- ✅ Web 管理界面
- ✅ 完善的文档
```

---

## 🎯 推荐配置

### 开发环境

```
Broker: Mosquitto
配置: 匿名访问
工具: MQTT Explorer（图形界面） + mosquitto_sub/pub（命令行）
端口: 1883
日志: 完整日志
```

### 测试环境

```
Broker: Mosquitto 或 EMQX
配置: 用户名密码认证 + ACL
工具: MQTTX + 自动化测试脚本
端口: 1883
日志: 错误和警告
```

### 生产环境

```
Broker: EMQX 或 HiveMQ
配置: TLS/SSL + 认证 + ACL + 集群
工具: 监控告警系统
端口: 8883（TLS）
日志: 错误日志 + 审计日志
```

---

## ✅ 快速开始

最简单的调试流程：

```bash
# 1. 安装 Mosquitto
sudo apt-get install -y mosquitto mosquitto-clients

# 2. 启动服务
sudo systemctl start mosquitto

# 3. 终端 1: 订阅所有消息
mosquitto_sub -h localhost -p 1883 -t '#' -v

# 4. 终端 2: 发布测试消息
mosquitto_pub -h localhost -p 1883 -t test -m "Hello MQTT"

# 5. 配置 xlinks 连接到 127.0.0.1:1883

# 6. 在终端 1 观察 xlinks 发送的消息
```

---

**推荐**: 使用 **Mosquitto + MQTT Explorer** 组合，既简单又强大！

**创建时间**: 2025-10-15  
**适用版本**: xlinks 1.0.0

