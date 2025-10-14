# xlinks 北向插件部署指南

## 📋 目录

1. [环境要求](#环境要求)
2. [编译构建](#编译构建)
3. [打包发布](#打包发布)
4. [安装部署](#安装部署)
5. [配置说明](#配置说明)
6. [启动验证](#启动验证)
7. [升级更新](#升级更新)
8. [卸载清理](#卸载清理)

---

## 🔧 环境要求

### 硬件要求

| 项目 | 最低要求 | 推荐配置 |
|------|----------|----------|
| CPU | ARM Cortex-A9 | ARM Cortex-A53 或更高 |
| 内存 | 512 MB | 1 GB 或更大 |
| 存储 | 50 MB | 100 MB 或更大 |
| 网络 | 以太网 | 双网口（支持冗余） |

### 软件要求

- **操作系统**: Linux（内核 4.4+）
- **平台版本**: xboard V300R004C00B308_CP002B009 或更高
- **编译工具**: GCC 7.5+ 或 Clang 10+
- **CMake**: 3.10 或更高

### 依赖库

```bash
# 核心依赖
- mosquitto (libmosquitto-dev)  # MQTT 客户端库
- nlohmann-json                 # JSON 解析库
- protobuf                      # 数据序列化
- abseil-cpp                    # Google 基础库

# 可选依赖
- glog                          # 日志库
- gtest                         # 单元测试框架
```

---

## 🔨 编译构建

### 1. 准备源代码

```bash
# 克隆代码仓库（如果还没有）
cd /path/to/xboard.v2

# 进入北向插件目录
cd north/xlinks

# 查看文件结构
tree .
```

### 2. 配置编译环境

```bash
# 创建构建目录
mkdir -p ../../build
cd ../../build

# 配置 CMake
cmake .. -DCMAKE_BUILD_TYPE=Release \
         -DCMAKE_INSTALL_PREFIX=/xbrother \
         -DENABLE_XLINKS_NORTH=ON

# 或者使用 Debug 模式（用于调试）
cmake .. -DCMAKE_BUILD_TYPE=Debug \
         -DENABLE_XLINKS_NORTH=ON
```

### 3. 编译动态库

```bash
# 编译 xlinks 插件
make xlinks_north -j4

# 查看编译结果
ls -lh north/libxlinks_north.so

# 检查动态库依赖
ldd north/libxlinks_north.so
```

### 4. 运行测试（可选）

```bash
# 编译测试程序
make xlinks_north_test

# 运行单元测试
./north/xlinks_north_test

# 运行集成测试
./scripts/test_xlinks.sh
```

---

## 📦 打包发布

### 1. 创建插件包目录结构

```bash
# 设置版本号
VERSION=1.0.0

# 创建目录
mkdir -p xlinks_north_v${VERSION}/{aarch64,x86_64}

# 目录结构
xlinks_north_v1.0.0/
├── aarch64/
│   ├── libxlinks_north.so
│   ├── mainfest.json
│   ├── uiSchema.json
│   └── configs/
│       ├── config.json
│       └── example.json
└── x86_64/
    └── ...
```

### 2. 复制文件（ARM 平台）

```bash
# 复制动态库
cp build/north/libxlinks_north.so xlinks_north_v${VERSION}/aarch64/

# 复制配置文件
cp north/xlinks/configs/mainfest.json xlinks_north_v${VERSION}/aarch64/
cp north/xlinks/configs/uiSchema.json xlinks_north_v${VERSION}/aarch64/
cp -r north/xlinks/configs xlinks_north_v${VERSION}/aarch64/

# 复制文档
cp north/xlinks/README.md xlinks_north_v${VERSION}/aarch64/
cp north/xlinks/DEPLOY.md xlinks_north_v${VERSION}/aarch64/
```

### 3. 复制文件（x86_64 平台）

```bash
# 如果需要支持 x86_64，需要在 x86_64 机器上重新编译
# 然后复制到 x86_64 目录
cp build/north/libxlinks_north.so xlinks_north_v${VERSION}/x86_64/
cp north/xlinks/configs/* xlinks_north_v${VERSION}/x86_64/
# ... 其他文件
```

### 4. 生成校验和

```bash
# 为每个平台生成 MD5 校验和
cd xlinks_north_v${VERSION}/aarch64
md5sum libxlinks_north.so > MD5SUM
cd ../..

cd xlinks_north_v${VERSION}/x86_64
md5sum libxlinks_north.so > MD5SUM
cd ../..
```

### 5. 打包压缩

```bash
# 打包为 tar.gz
tar -czf xlinks_north_v${VERSION}.tar.gz xlinks_north_v${VERSION}/

# 查看打包结果
ls -lh xlinks_north_v${VERSION}.tar.gz

# 验证压缩包
tar -tzf xlinks_north_v${VERSION}.tar.gz | head -20
```

---

## 🚀 安装部署

### 方式1: Web 界面安装（推荐）

1. **登录 xboard Web 管理界面**
   ```
   http://<设备IP>/
   ```

2. **进入插件管理**
   ```
   系统设置 → 插件管理 → 北向插件
   ```

3. **上传插件包**
   - 点击"上传插件"按钮
   - 选择 `xlinks_north_v1.0.0.tar.gz`
   - 点击"确定"

4. **等待安装完成**
   - 系统会自动检查版本
   - 执行预处理脚本
   - 解压文件到指定位置
   - 执行后处理脚本

5. **验证安装**
   - 插件列表中显示 "xlinks"
   - 状态为"已安装"
   - 版本号为 "1.0.0"

### 方式2: 命令行安装

```bash
# 1. 上传插件包到设备
scp xlinks_north_v1.0.0.tar.gz root@<设备IP>:/tmp/

# 2. SSH 登录设备
ssh root@<设备IP>

# 3. 解压插件包
cd /tmp
tar -xzf xlinks_north_v1.0.0.tar.gz

# 4. 执行安装脚本（根据架构选择）
cd xlinks_north_v1.0.0/aarch64

# 5. 创建安装目录
mkdir -p /xbrother/north/xlinks

# 6. 复制文件
cp libxlinks_north.so /xbrother/north/xlinks/
cp mainfest.json /xbrother/north/xlinks/
cp uiSchema.json /xbrother/north/xlinks/
cp -r configs /xbrother/north/xlinks/

# 7. 设置权限
chmod 755 /xbrother/north/xlinks/libxlinks_north.so
chmod 644 /xbrother/north/xlinks/*.json

# 8. 创建缓存目录
mkdir -p /opt/data/breakCache
mkdir -p /media/mmcblk0p1/breakCache

# 9. 重启 xboard 服务
systemctl restart xboard
```

### 方式3: 远程部署脚本

创建自动化部署脚本 `deploy.sh`:

```bash
#!/bin/bash
# xlinks 北向插件自动部署脚本

set -e

# 配置参数
DEVICE_IP="192.168.1.100"
USER="root"
PASSWORD="password"
PLUGIN_FILE="xlinks_north_v1.0.0.tar.gz"
ARCH="aarch64"  # 或 x86_64

echo "开始部署 xlinks 北向插件到 ${DEVICE_IP}..."

# 1. 上传插件包
echo "1. 上传插件包..."
sshpass -p "${PASSWORD}" scp ${PLUGIN_FILE} ${USER}@${DEVICE_IP}:/tmp/

# 2. 远程执行安装
echo "2. 执行安装..."
sshpass -p "${PASSWORD}" ssh ${USER}@${DEVICE_IP} << 'EOF'
  cd /tmp
  tar -xzf xlinks_north_v1.0.0.tar.gz
  cd xlinks_north_v1.0.0/${ARCH}
  
  mkdir -p /xbrother/north/xlinks
  cp libxlinks_north.so /xbrother/north/xlinks/
  cp mainfest.json /xbrother/north/xlinks/
  cp uiSchema.json /xbrother/north/xlinks/
  cp -r configs /xbrother/north/xlinks/
  
  chmod 755 /xbrother/north/xlinks/libxlinks_north.so
  
  mkdir -p /opt/data/breakCache
  mkdir -p /media/mmcblk0p1/breakCache
  
  systemctl restart xboard
  
  echo "安装完成！"
EOF

echo "部署完成！"
```

---

## ⚙️ 配置说明

### 配置文件位置

```
/xbrother/north/xlinks/
├── libxlinks_north.so       # 动态库
├── mainfest.json            # 插件元数据
├── uiSchema.json            # Web UI 配置
└── configs/
    ├── config.json          # 默认配置
    └── example.json         # 配置示例
```

### 修改默认配置

```bash
# 编辑默认配置
vi /xbrother/north/xlinks/configs/config.json

# 修改示例
{
  "defaultOptions": {
    "keepAlive": 30,        # 修改心跳间隔为 30 秒
    "breakpoint": 1,        # 默认启用断点续传
    "maxCache": 500.0       # 增大缓存到 500MB
  }
}

# 重启服务使配置生效
systemctl restart xboard
```

---

## ✅ 启动验证

### 1. 检查插件加载

```bash
# 查看 xboard 日志
tail -f /var/log/xboard.log | grep xlinks

# 预期输出
[INFO] xlinksCenter::InitNorth begin
[INFO] InitShm success
[INFO] InitSubSpotValue success
[INFO] InitSubEvent success
[INFO] xlinksCenter::InitNorth success
```

### 2. 检查动态库依赖

```bash
# 检查动态库是否正常加载
ldd /xbrother/north/xlinks/libxlinks_north.so

# 预期输出
linux-vdso.so.1
libmosquitto.so.1 => /usr/lib/libmosquitto.so.1
libpthread.so.0 => /lib/libpthread.so.0
libstdc++.so.6 => /usr/lib/libstdc++.so.6
libc.so.6 => /lib/libc.so.6
```

### 3. 添加测试实例

通过 Web 界面添加一个测试实例：

```json
{
  "name": "测试实例",
  "protocol": "xlinks",
  "target": "127.0.0.1:1883",
  "guid": "TEST_DEVICE_001",
  "keepAlive": 60
}
```

### 4. 查看连接状态

```bash
# 查看连接日志
tail -f /var/log/xboard.log | grep "TEST_DEVICE_001"

# 预期输出
[INFO] Init success, id:TEST_DEVICE_001
[INFO] Connecting to 127.0.0.1:1883, id:TEST_DEVICE_001
[INFO] Connected successfully, id:TEST_DEVICE_001
[INFO] Device online message sent, id:TEST_DEVICE_001
```

### 5. 测试数据推送

```bash
# 使用 mosquitto_sub 订阅测试
mosquitto_sub -h 127.0.0.1 -p 1883 \
              -t "/xlinks-iot/TEST_DEVICE_001/properties/report" \
              -v

# 应该能看到属性上报消息
```

---

## 🔄 升级更新

### 升级步骤

1. **备份当前版本**
   ```bash
   cp -r /xbrother/north/xlinks /xbrother/north/xlinks.backup
   ```

2. **停止服务**
   ```bash
   systemctl stop xboard
   ```

3. **安装新版本**（按照上面的安装步骤）

4. **检查配置兼容性**
   ```bash
   diff /xbrother/north/xlinks.backup/configs/config.json \
        /xbrother/north/xlinks/configs/config.json
   ```

5. **启动服务**
   ```bash
   systemctl start xboard
   ```

6. **验证升级**
   ```bash
   tail -f /var/log/xboard.log | grep xlinks
   ```

### 回滚操作

如果升级失败，可以快速回滚：

```bash
# 停止服务
systemctl stop xboard

# 恢复备份
rm -rf /xbrother/north/xlinks
mv /xbrother/north/xlinks.backup /xbrother/north/xlinks

# 启动服务
systemctl start xboard
```

---

## 🗑️ 卸载清理

### 完全卸载

```bash
# 1. 停止服务
systemctl stop xboard

# 2. 删除插件文件
rm -rf /xbrother/north/xlinks

# 3. 清理缓存数据
rm -rf /opt/data/breakCache
rm -rf /media/mmcblk0p1/breakCache
rm -rf /media/mmcblk1p1/breakCache

# 4. 重启服务
systemctl start xboard

# 5. 验证卸载
ls /xbrother/north/ | grep xlinks
# 应该没有输出
```

### 保留数据的卸载

如果只想删除插件，但保留缓存数据：

```bash
# 只删除插件文件
rm -rf /xbrother/north/xlinks

# 重启服务
systemctl restart xboard
```

---

## 📝 注意事项

1. **断点续传数据**: 卸载前如果启用了断点续传，注意备份缓存数据
2. **多实例配置**: 卸载会删除所有实例配置，请提前导出
3. **日志文件**: `/var/log/xboard.log` 中的 xlinks 日志不会被删除
4. **权限问题**: 安装和卸载需要 root 权限

---

## 🆘 常见问题

### Q1: 安装失败，提示"内存不足"
**A**: 检查可用内存，至少需要 64MB 可用内存。
```bash
free -h | grep buffers/cache
```

### Q2: 动态库加载失败
**A**: 检查依赖库是否安装完整。
```bash
ldd /xbrother/north/xlinks/libxlinks_north.so
```

### Q3: 断点续传不工作
**A**: 检查 TF 卡或本地存储空间。
```bash
df -h | grep -E "mmcblk|/opt/data"
```

---

**部署脚本维护者**: xbrother 运维团队  
**最后更新**: 2025-01-14  
**版本**: v1.0.0

