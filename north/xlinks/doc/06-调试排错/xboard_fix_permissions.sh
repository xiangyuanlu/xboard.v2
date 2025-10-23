#!/bin/bash
# xboard.v2 权限修复脚本

echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "🔧 xboard.v2 权限修复脚本"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "时间: $(date)"
echo ""

# 设置主路径
MAINPATH="/xbrother/app/xboard.v2"

echo "📁 主路径: ${MAINPATH}"
echo ""

# 1. 创建必要的目录
echo "📂 1. 创建必要的目录..."
mkdir -p /xbrother/data/log
mkdir -p /xbrother/data/db
mkdir -p /xbrother/data/queue
mkdir -p /xbrother/data/tfcard
mkdir -p /xbrother/data/tsdb
mkdir -p /xbrother/log/xboard.v2

echo "✅ 目录创建完成"
echo ""

# 2. 设置目录权限
echo "🔐 2. 设置目录权限..."
chown -R xbrother:xbrother /xbrother/data
chown -R xbrother:xbrother /xbrother/log
chmod -R 755 /xbrother/data
chmod -R 755 /xbrother/log

echo "✅ 权限设置完成"
echo ""

# 3. 检查权限
echo "🔍 3. 检查权限设置..."
echo "数据目录权限:"
ls -la /xbrother/data/
echo ""
echo "日志目录权限:"
ls -la /xbrother/log/
echo ""

# 4. 测试写入权限
echo "🧪 4. 测试写入权限..."
echo "测试日志文件写入..."
if touch /xbrother/data/log/xboardRun.log 2>/dev/null; then
    echo "✅ 日志文件写入测试成功"
    rm -f /xbrother/data/log/xboardRun.log
else
    echo "❌ 日志文件写入测试失败"
fi

echo ""

# 5. 启动 xboard.v2
echo "🚀 5. 启动 xboard.v2..."
echo "设置环境变量..."
export LD_LIBRARY_PATH="${MAINPATH}/libs:$LD_LIBRARY_PATH"
export STXXLCFG="${MAINPATH}/config/north_fail_queue.stxxl"

echo "切换到主目录..."
cd "${MAINPATH}"

echo "启动命令: ./bin/xboard.v2 -f config/xboard.json -e config/env.json"
echo "按 Ctrl+C 停止"
echo ""

# 启动程序
./bin/xboard.v2 -f config/xboard.json -e config/env.json
