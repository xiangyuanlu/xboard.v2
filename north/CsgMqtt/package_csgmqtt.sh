#!/bin/bash

# CsgMqtt 北向插件打包脚本
# 使用方法: ./package_csgmqtt.sh [架构] [版本]
# 示例: ./package_csgmqtt.sh armv5 1.0.8

set -e

# 默认参数
ARCH=${1:-armv5}
VERSION=${2:-""}

# 路径定义
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"
PACKAGE_DIR="$PROJECT_ROOT/xboard.v2/dist/package/csgMqtt"
CONFIG_DIR="$SCRIPT_DIR/configs"
BUILD_DIR="$PROJECT_ROOT/xboard.v2/dist/package/csgMqtt"

echo "=========================================="
echo "CsgMqtt 北向插件打包工具"
echo "=========================================="
echo "架构: $ARCH"
echo "项目根目录: $PROJECT_ROOT"
echo "打包目录: $PACKAGE_DIR"
echo "配置文件目录: $CONFIG_DIR"
echo ""

# 检查构建目录是否存在
if [ ! -d "$PROJECT_ROOT/xboard.v2/build" ]; then
    echo "错误: 构建目录不存在: $PROJECT_ROOT/xboard.v2/build"
    echo "请先运行: cd $PROJECT_ROOT/xboard.v2 && mkdir -p build && cd build && cmake .."
    exit 1
fi

echo "[INFO] 开始编译插件..."
cd "$PROJECT_ROOT/xboard.v2/build"
if ! make csgmqtt_northor; then
    echo "错误: 编译失败"
    echo "请检查编译错误信息"
    exit 1
fi
echo "[INFO] 编译完成"

# 检查编译产物
echo "[INFO] 检查编译产物..."
if [ ! -f "$BUILD_DIR/libcsgmqtt_northor.so" ]; then
    echo "错误: 未找到编译产物 libcsgmqtt_northor.so"
    echo "期望路径: $BUILD_DIR/libcsgmqtt_northor.so"
    echo "请先编译插件: cd $PROJECT_ROOT/xboard.v2/build && make csgmqtt_northor"
    exit 1
fi
echo "[INFO] 编译产物检查通过: $BUILD_DIR/libcsgmqtt_northor.so ($(du -h "$BUILD_DIR/libcsgmqtt_northor.so" | cut -f1))"

# 检查配置文件
echo "[INFO] 检查配置文件..."
if [ ! -f "$CONFIG_DIR/mainfest.json" ]; then
    echo "错误: 配置文件不存在: $CONFIG_DIR/mainfest.json"
    exit 1
fi
if [ ! -f "$CONFIG_DIR/uiSchema.json" ]; then
    echo "错误: 配置文件不存在: $CONFIG_DIR/uiSchema.json"
    exit 1
fi
echo "[INFO] 配置文件检查通过"

# 创建打包目录
ARCH_DIR="$PACKAGE_DIR/$ARCH"
echo "[INFO] 创建打包目录: $ARCH_DIR"
mkdir -p "$ARCH_DIR"

echo ""
echo "[INFO] 步骤 1: 复制文件到打包目录..."
if ! cp -v "$BUILD_DIR/libcsgmqtt_northor.so" "$ARCH_DIR/"; then
    echo "错误: 复制动态库失败"
    exit 1
fi
if ! cp -v "$CONFIG_DIR/mainfest.json" "$ARCH_DIR/"; then
    echo "错误: 复制 mainfest.json 失败"
    exit 1
fi
if ! cp -v "$CONFIG_DIR/uiSchema.json" "$ARCH_DIR/"; then
    echo "错误: 复制 uiSchema.json 失败"
    exit 1
fi

# 获取版本号
if [ -z "$VERSION" ]; then
    VERSION=$(grep -o '"version": "[^"]*"' "$ARCH_DIR/mainfest.json" | cut -d'"' -f4)
    if [ -z "$VERSION" ]; then
        echo "错误: 无法从 mainfest.json 中提取版本号"
        exit 1
    fi
fi
echo "[INFO] 版本号: $VERSION"

# 更新打包时间
DATE=$(date "+%Y-%m-%d")
if ! sed -i "s/\"createTime\": \".*\"/\"createTime\": \"$DATE\"/g" "$ARCH_DIR/mainfest.json"; then
    echo "警告: 更新 createTime 失败，继续打包..."
fi

echo ""
echo "[INFO] 步骤 2: 创建 tar 包..."
cd "$PACKAGE_DIR"
PACKAGE_NAME="CsgMqtt_${VERSION}.tar"

# 如果已存在同名包，先备份
if [ -f "$PACKAGE_NAME" ]; then
    BACKUP_NAME="${PACKAGE_NAME}.backup.$(date +%Y%m%d_%H%M%S)"
    echo "[INFO] 发现已存在的包，备份为: $BACKUP_NAME"
    mv "$PACKAGE_NAME" "$BACKUP_NAME"
fi

if ! tar -cvf "$PACKAGE_NAME" "$ARCH/"; then
    echo "错误: 创建 tar 包失败"
    exit 1
fi

echo ""
echo "=========================================="
echo "打包完成!"
echo "=========================================="
echo "包名: $PACKAGE_NAME"
echo "版本: $VERSION"
echo "架构: $ARCH"
echo "日期: $DATE"
echo "位置: $PACKAGE_DIR/$PACKAGE_NAME"
echo "大小: $(du -h "$PACKAGE_NAME" | cut -f1)"
echo ""

# 验证 tar 包
echo "[INFO] 验证 tar 包..."
if ! tar -tf "$PACKAGE_NAME" > /dev/null 2>&1; then
    echo "错误: tar 包验证失败，包可能已损坏"
    exit 1
fi

echo "包内容:"
tar -tvf "$PACKAGE_NAME"
echo ""
echo "[INFO] tar 包验证通过"
echo ""
echo "=========================================="
echo "打包成功完成!"
echo "=========================================="

