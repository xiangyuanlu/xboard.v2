#!/bin/bash
# xlinks 北向插件标准打包脚本
# 参考 north/packer.sh 的标准格式

set -e

# 配置参数
NORTH_NAME="xlinks"
TARGET_ARCH="${1:-armv5}"  # 默认armv5，可通过参数指定

echo "========================================
  xlinks 北向插件标准打包工具
========================================"
echo
echo "📦 打包配置:"
echo "   北向名称: ${NORTH_NAME}"
echo "   目标架构: ${TARGET_ARCH}"
echo

# 路径配置
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DIST_DIR="${SCRIPT_DIR}/../../dist/package/${NORTH_NAME}"
CONFIGS_DIR="${SCRIPT_DIR}/configs"

# 检查目录
if [ ! -d "${DIST_DIR}" ]; then
    echo "❌ 错误: 找不到编译输出目录 ${DIST_DIR}"
    echo "   请先编译: cd xboard.v2/build && make xlinks_northor"
    exit 1
fi

if [ ! -d "${CONFIGS_DIR}" ]; then
    echo "❌ 错误: 找不到配置目录 ${CONFIGS_DIR}"
    exit 1
fi

# 检查.so文件
if [ ! -f "${DIST_DIR}/libxlinks_northor.so" ]; then
    echo "❌ 错误: 找不到插件文件 libxlinks_northor.so"
    exit 1
fi

# 检查配置文件
REQUIRED_FILES=("mainfest.json" "uiSchema.json" "config.json")
for file in "${REQUIRED_FILES[@]}"; do
    if [ ! -f "${CONFIGS_DIR}/${file}" ]; then
        echo "❌ 错误: 找不到配置文件 ${file}"
        exit 1
    fi
done

echo "✅ 检查通过，开始打包..."
echo

# 进入dist目录
cd "${DIST_DIR}"

# 1. 复制配置文件
echo "📋 复制配置文件..."
cp "${CONFIGS_DIR}"/* .

# 2. 读取版本号
VERSION=$(cat mainfest.json | grep version | awk -F '"' '{print $4}')
echo "   版本号: ${VERSION}"

# 3. 更新打包时间
DATE=$(date "+%Y-%m-%d")
echo "   打包日期: ${DATE}"
if [[ "$OSTYPE" == "darwin"* ]]; then
    # macOS
    sed -i '' 's/\("createTime": "\).*/\1'"${DATE}"'"/g' mainfest.json
else
    # Linux
    sed -i 's/\("createTime": "\).*/\1'"${DATE}"'"/g' mainfest.json
fi

# 4. 创建架构目录
echo
echo "📁 创建架构目录: ${TARGET_ARCH}"
mkdir -p "${TARGET_ARCH}"

# 5. 移动非目录、非tar文件到架构目录（排除.so文件）
echo "📦 整理文件结构..."
# 移动配置文件
for file in *.json; do
    if [ -f "$file" ]; then
        mv "$file" "${TARGET_ARCH}/"
        echo "   ✓ $file"
    fi
done

# 6. 复制.so文件到架构目录
echo "📚 复制插件库..."
if [ -f "libxlinks_northor.so" ]; then
    cp libxlinks_northor.so "${TARGET_ARCH}/"
    echo "   ✓ libxlinks_northor.so"
fi

# 7. 打包
PACKAGE_NAME="${NORTH_NAME}_${VERSION}.tar"
echo
echo "🔨 打包中..."
tar -cvf "${PACKAGE_NAME}" "${TARGET_ARCH}"

# 8. 生成tar.gz
echo
echo "🗜️  压缩中..."
gzip -f "${PACKAGE_NAME}"
PACKAGE_GZ="${PACKAGE_NAME}.gz"

# 9. 生成MD5
echo "🔐 生成MD5校验..."
md5sum "${PACKAGE_GZ}" > "${PACKAGE_GZ}.md5"

# 10. 显示结果
echo
echo "========================================"
echo "✅ 打包完成！"
echo "========================================"
echo
echo "📦 输出文件:"
ls -lh "${PACKAGE_GZ}"
ls -lh "${PACKAGE_GZ}.md5"
echo
echo "📁 输出位置:"
echo "   ${DIST_DIR}/${PACKAGE_GZ}"
echo
echo "🔐 MD5校验:"
cat "${PACKAGE_GZ}.md5"
echo
echo "📋 包含内容:"
tar -tzf "${PACKAGE_GZ}" | head -20
echo

# 11. 验证打包
echo "🧪 验证打包..."
VERIFY_DIR=$(mktemp -d)
cd "${VERIFY_DIR}"
tar -xzf "${DIST_DIR}/${PACKAGE_GZ}"

if [ -f "${TARGET_ARCH}/libxlinks_northor.so" ] && \
   [ -f "${TARGET_ARCH}/mainfest.json" ] && \
   [ -f "${TARGET_ARCH}/uiSchema.json" ]; then
    echo "✅ 打包验证成功"
    echo
    echo "📂 目录结构:"
    tree "${TARGET_ARCH}" 2>/dev/null || ls -laR "${TARGET_ARCH}"
else
    echo "❌ 打包验证失败"
    ls -laR "${TARGET_ARCH}"
fi

# 清理
rm -rf "${VERIFY_DIR}"

echo
echo "========================================"
echo "🎉 xlinks 北向插件打包完成！"
echo "========================================"
echo
echo "✨ 使用方法:"
echo "   解压: tar -xzf ${PACKAGE_GZ}"
echo "   安装: cp ${TARGET_ARCH}/* /opt/xbrother/xboard.v2/north/${NORTH_NAME}/"
echo

