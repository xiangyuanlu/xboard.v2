#!/bin/bash

# 北向插件打包工具
# 使用方法: ./packer.sh <插件名> [架构]
# 示例: ./packer.sh xlinks armv5

# 启用严格错误处理
set -e

# 默认架构
targetArch=armv5

# 参数检查
if [ "$1" = "" ]; then
    echo "错误: 未指定北向插件名称"
    echo "使用方法: ./packer.sh <插件名> [架构]"
    exit 1
fi

if [ "$2" != "" ]; then
    targetArch=$2
fi

northTarget=$1
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📦 开始打包北向插件: $northTarget"
echo "🏗️  目标架构: $targetArch"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

# 检查插件目录是否存在
if [ ! -d "$northTarget" ]; then
    echo "❌ 错误: 插件目录 '$northTarget' 不存在"
    exit 1
fi

# 检查 configs 目录是否存在
if [ ! -d "$northTarget/configs" ]; then
    echo "❌ 错误: 配置目录 '$northTarget/configs' 不存在"
    exit 1
fi

# 检查 mainfest.json 是否存在
if [ ! -f "$northTarget/configs/mainfest.json" ]; then
    echo "❌ 错误: mainfest.json 不存在"
    exit 1
fi

# 源配置目录（当前在 north/ 目录下）
sourcePwd=$(pwd)
configDir="$sourcePwd/$northTarget/configs"

# 目标目录
targetPwd="$sourcePwd/../dist/package/$northTarget"

# 创建目标目录
mkdir -p "$targetPwd"
echo "✅ 源目录: $sourcePwd/$northTarget"
echo "✅ 目标目录: $targetPwd"

# 进入临时工作目录
cd "$targetPwd"

# 清理旧文件（防止残留）
echo "🧹 清理旧文件..."
rm -rf ${targetArch} *.tar *.md5

# 复制配置文件
echo "📋 复制配置文件..."
cp -v "$configDir/"* .

# 获取版本号
version=$(grep -oP '(?<="version": ")[^"]*' mainfest.json)
if [ -z "$version" ]; then
    echo "❌ 错误: 无法从 mainfest.json 获取版本号"
    exit 1
fi
echo "📌 插件版本: $version"

# 包名
packageName="${northTarget}_${version}.tar"

# 更新打包时间（使用临时文件，避免 sed -i 的问题）
echo "🕒 更新打包时间..."
currentDate=$(date "+%Y-%m-%d")
tmpFile=$(mktemp)
sed 's/\("createTime": "\)[^"]*\(".*\)/\1'"$currentDate"'\2/' mainfest.json > "$tmpFile"
if [ -s "$tmpFile" ]; then
    mv "$tmpFile" mainfest.json
    echo "✅ 打包时间: $currentDate"
else
    echo "⚠️  警告: 更新时间失败，使用原有时间"
    rm -f "$tmpFile"
fi

# 创建架构目录
mkdir -p ${targetArch}
echo "📁 创建架构目录: ${targetArch}/"

# 复制动态库（支持多个 .so 文件）
echo "📚 复制动态库..."
lib_count=0
for lib in lib*.so; do
    if [ -f "$lib" ]; then
        cp -v "$lib" ${targetArch}/
        lib_count=$((lib_count + 1))
    fi
done

if [ $lib_count -eq 0 ]; then
    echo "❌ 错误: 未找到动态库文件 (lib*.so)"
    exit 1
fi
echo "✅ 复制了 $lib_count 个动态库"

# 复制配置文件到架构目录
echo "⚙️  复制配置文件..."
cp -v mainfest.json ${targetArch}/
cp -v uiSchema.json ${targetArch}/ 2>/dev/null || echo "⚠️  uiSchema.json 不存在，跳过"

# 检查是否需要包含 config.json
if grep -q '"configs":\s*\["config.json"\]' mainfest.json; then
    if [ -f "config.json" ]; then
        cp -v config.json ${targetArch}/
        echo "✅ 包含 config.json"
    else
        echo "⚠️  警告: mainfest.json 声明了 config.json 但文件不存在"
    fi
else
    echo "ℹ️  不包含 config.json（按 mainfest.json 配置）"
fi

# 打包
echo "📦 开始打包..."
tar -czf "$packageName" ${targetArch}

# 生成 MD5
echo "🔐 生成 MD5 校验..."
md5sum "$packageName" > "${packageName}.md5"

# 显示结果
echo ""
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "✅ 打包完成！"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📦 插件包: $packageName"
echo "📂 位置: $targetPwd/"
echo "📏 大小: $(du -h "$packageName" | awk '{print $1}')"
echo "🔐 MD5: $(cat "${packageName}.md5" | awk '{print $1}')"
echo "📅 日期: $currentDate"
echo ""
echo "📋 包内容:"
tar -tzf "$packageName" | head -20
if [ $(tar -tzf "$packageName" | wc -l) -gt 20 ]; then
    echo "... (省略部分内容)"
fi
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
