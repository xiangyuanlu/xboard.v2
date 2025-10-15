#!/bin/bash
# xlinks 北向插件打包脚本
# 参考iec61850打包方式

VERSION="v1.0.0"
PACKAGE_NAME="xlinks_northor_${VERSION}.tar.gz"
SOURCE_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
PACKAGE_DIR="${SOURCE_DIR}/dist/package/xlinks"
OUTPUT_DIR="${SOURCE_DIR}/dist/package"

echo "========================================"
echo "  xlinks 北向插件打包工具"
echo "========================================"
echo

# 检查插件是否存在
if [ ! -f "${PACKAGE_DIR}/libxlinks_northor.so" ]; then
    echo "❌ 错误: 未找到 libxlinks_northor.so"
    echo "   请先编译xlinks插件: make xlinks_northor"
    exit 1
fi

echo "📦 准备打包..."
echo "   源目录: ${PACKAGE_DIR}"
echo "   输出文件: ${OUTPUT_DIR}/${PACKAGE_NAME}"
echo

# 创建临时打包目录
TEMP_DIR=$(mktemp -d)
mkdir -p "${TEMP_DIR}/xlinks"

# 复制插件文件
echo "📋 复制插件文件..."
cp "${PACKAGE_DIR}/libxlinks_northor.so" "${TEMP_DIR}/xlinks/"

# 创建README
cat > "${TEMP_DIR}/xlinks/README.md" << 'EOF'
# xlinks 北向插件

## 简介
xlinks是xboard平台的北向插件，用于对接xlinks IoT平台。

## 版本信息
- 版本: v1.0.0
- 架构: ARM 32-bit (EABI5)
- 编译日期: 2025-10-14

## 安装方法

### 1. 复制插件
```bash
sudo cp libxlinks_northor.so /opt/xbrother/xboard.v2/libs/
```

### 2. 配置北向
在xboard配置文件中添加xlinks北向配置：
```json
{
  "id": "xlinks_001",
  "name": "xlinks",
  "target": "mqtt.server.com:1883",
  "guid": "your-device-guid",
  "breakPoint": 1,
  "timingPush": 1,
  "pushInterval": 300,
  "protocol": "xlinks",
  "enable": true
}
```

### 3. 重启xboard服务
```bash
sudo systemctl restart xboard
```

## 功能特性

### 已实现
- ✅ MQTT连接与通信
- ✅ 设备注册与认证
- ✅ 测点值推送（PUSHDIRECT模式）
- ✅ 事件推送
- ✅ 资源推送
- ✅ 定时推送控制
- ✅ 连接状态管理

### 待完善
- ⏳ 断点续传（简化实现）
- ⏳ 远程控制（RPC）
- ⏳ 事件确认
- ⏳ 共享内存资源读取

## 配置说明

| 参数 | 说明 | 默认值 |
|------|------|--------|
| target | MQTT服务器地址:端口 | - |
| guid | 设备GUID | - |
| breakPoint | 是否启用断点续传 | 0 |
| timingPush | 是否启用定时推送 | 0 |
| pushInterval | 推送间隔（秒） | 300 |

## 注意事项

1. 确保MQTT服务器地址可访问
2. GUID需要在xlinks平台预先注册
3. 测试环境建议关闭断点续传（breakPoint=0）
4. 生产环境建议启用定时推送减少数据量

## 技术支持

- 项目地址: /home/xbrother/project-new/au02
- 编译文档: xboard.v2/north/xlinks/编译修复说明.md

EOF

# 创建版本信息文件
cat > "${TEMP_DIR}/xlinks/VERSION" << EOF
VERSION=${VERSION}
BUILD_DATE=$(date '+%Y-%m-%d %H:%M:%S')
ARCH=ARM32 (EABI5)
SIZE=$(ls -lh "${PACKAGE_DIR}/libxlinks_northor.so" | awk '{print $5}')
EOF

# 显示文件信息
echo "📄 插件信息:"
file "${PACKAGE_DIR}/libxlinks_northor.so"
echo
ls -lh "${PACKAGE_DIR}/libxlinks_northor.so"
echo

# 打包
echo "🔨 正在打包..."
cd "${TEMP_DIR}"
tar -czf "${OUTPUT_DIR}/${PACKAGE_NAME}" xlinks/

# 生成MD5
echo "🔐 生成MD5校验..."
cd "${OUTPUT_DIR}"
md5sum "${PACKAGE_NAME}" > "${PACKAGE_NAME}.md5"

# 清理临时目录
rm -rf "${TEMP_DIR}"

# 输出结果
echo
echo "========================================"
echo "✅ 打包完成！"
echo "========================================"
echo
echo "📦 打包文件:"
ls -lh "${OUTPUT_DIR}/${PACKAGE_NAME}"
echo
echo "🔐 MD5校验:"
cat "${OUTPUT_DIR}/${PACKAGE_NAME}.md5"
echo
echo "📁 输出目录: ${OUTPUT_DIR}"
echo

# 解压测试
echo "🧪 解压测试..."
VERIFY_DIR=$(mktemp -d)
cd "${VERIFY_DIR}"
tar -xzf "${OUTPUT_DIR}/${PACKAGE_NAME}"
if [ -f "xlinks/libxlinks_northor.so" ] && [ -f "xlinks/README.md" ]; then
    echo "✅ 解压验证成功"
    ls -la xlinks/
else
    echo "❌ 解压验证失败"
fi
rm -rf "${VERIFY_DIR}"

echo
echo "🎉 xlinks 北向插件打包完成！"

