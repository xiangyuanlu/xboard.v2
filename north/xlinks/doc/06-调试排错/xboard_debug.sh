#!/bin/bash
# xboard.v2 完整调试脚本（基于 xboardConsole 分析）

echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "🔍 xboard.v2 完整调试脚本（基于 xboardConsole 分析）"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "时间: $(date)"
echo ""

# 1. 设置主路径（与 xboardConsole 脚本一致）
MAINPATH="/xbrother/app/xboard.v2"
SVRNAME="xboard.v2"
SVRBIN="${MAINPATH}/bin/${SVRNAME}"
SVRCONF="${MAINPATH}/config/xboard.json"
ENVCONF="${MAINPATH}/config/env.json"
ARCH="x86"  # 根据实际架构调整

echo "📁 主路径: ${MAINPATH}"
echo "📄 可执行文件: ${SVRBIN}"
echo "⚙️  配置文件: ${SVRCONF}, ${ENVCONF}"
echo "🏗️  架构: ${ARCH}"
echo ""

# 2. 停止现有服务
echo "🛑 1. 停止现有服务..."
sudo systemctl stop xboard 2>/dev/null
sudo monit stop xboard 2>/dev/null

# 使用脚本中的进程查找逻辑
if [ "${ARCH}" == "x86" ]; then
    pid=`ps -ef | grep "${SVRNAME} -f.*xboard.json -e.*env.json" | grep -v "grep" | awk '{print $2}'`
else
    pid=`ps -ef | grep "${SVRNAME} -f.*xboard.json -e.*env.json" | grep -v "grep" | awk '{print $1}'`
fi

if [ -n "$pid" ]; then
    echo "找到进程 $pid，发送 SIGTERM 信号..."
    kill -15 $pid
    sleep 2
    # 检查进程是否还在运行
    if ps -p $pid > /dev/null 2>&1; then
        echo "进程仍在运行，强制终止..."
        kill -9 $pid
    fi
else
    echo "未找到运行中的 xboard.v2 进程"
fi

# 强制清理
sudo pkill -9 xboard.v2 2>/dev/null
echo "✅ 服务已停止"
echo ""

# 3. 检查环境
echo "🔍 2. 检查环境..."

# 检查可执行文件
if [ -f "${SVRBIN}" ]; then
    echo "✅ 可执行文件存在: ${SVRBIN}"
    ls -la "${SVRBIN}"
    file "${SVRBIN}"
else
    echo "❌ 可执行文件不存在: ${SVRBIN}"
    exit 1
fi

# 检查配置文件
echo ""
echo "📋 检查配置文件:"
if [ -f "${SVRCONF}" ]; then
    echo "✅ xboard.json 存在"
    ls -la "${SVRCONF}"
else
    echo "❌ xboard.json 不存在"
fi

if [ -f "${ENVCONF}" ]; then
    echo "✅ env.json 存在"
    ls -la "${ENVCONF}"
else
    echo "❌ env.json 不存在"
fi

# 检查 STXXL 配置文件
STXXLCFG="${MAINPATH}/config/north_fail_queue.stxxl"
if [ -f "${STXXLCFG}" ]; then
    echo "✅ north_fail_queue.stxxl 存在"
    ls -la "${STXXLCFG}"
else
    echo "⚠️  north_fail_queue.stxxl 不存在（可能正常）"
fi

# 检查库文件
echo ""
echo "📚 检查库文件:"
if [ -d "${MAINPATH}/libs" ]; then
    echo "✅ libs 目录存在"
    ls -la "${MAINPATH}/libs/" | head -10
else
    echo "⚠️  libs 目录不存在"
fi

# 检查依赖库
echo ""
echo "🔗 检查依赖库:"
# 先设置库路径再检查
export LD_LIBRARY_PATH="${MAINPATH}/libs:$LD_LIBRARY_PATH"
missing_libs=$(ldd "${SVRBIN}" 2>/dev/null | grep "not found")
if [ -n "$missing_libs" ]; then
    echo "❌ 发现缺失的库:"
    echo "$missing_libs"
    echo ""
    echo "🔧 尝试修复库路径问题..."
    # 检查 libs 目录中的库文件
    echo "libs 目录中的库文件:"
    ls -la "${MAINPATH}/libs/" | grep -E "\.(so|so\.)"
    echo ""
    echo "设置 LD_LIBRARY_PATH: ${MAINPATH}/libs"
else
    echo "✅ 所有依赖库正常"
fi

echo ""

# 4. 设置环境变量（与 xboardConsole 脚本一致）
echo "🌍 3. 设置环境变量..."
export LD_LIBRARY_PATH="${MAINPATH}/libs:$LD_LIBRARY_PATH"
export STXXLCFG="${MAINPATH}/config/north_fail_queue.stxxl"

echo "LD_LIBRARY_PATH: $LD_LIBRARY_PATH"
echo "STXXLCFG: $STXXLCFG"
echo ""

# 5. 检查配置文件内容
echo "📝 4. 检查配置文件内容..."

# 检查占位符
echo "检查配置文件中的占位符:"
if grep -q "@" "${MAINPATH}/config"/*.json 2>/dev/null; then
    echo "⚠️  发现未替换的占位符:"
    grep -r "@" "${MAINPATH}/config"/*.json 2>/dev/null | head -10
    echo ""
    echo "🔧 正在替换占位符..."
    # 替换常见占位符
    sed -i 's/@TIMESTAMP@/1645438889/g' "${MAINPATH}/config"/*.json
    sed -i 's/@RUNPATH@/\/xbrother\/app\/xboard.v2/g' "${MAINPATH}/config"/*.json
    sed -i 's/@STRATEGYVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@TSDBVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@NORTHVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@PROCESSVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@COLLECTVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@EVENTVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@GRPCVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@APIVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@NSQVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@MQTTVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@SNMPVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@MODBUSTCPVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@XBROTHERVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@104VER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@61850VER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@ASSETVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@BVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@CVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    sed -i 's/@TESTVER@/1.0.0/g' "${MAINPATH}/config"/*.json
    # 替换路径占位符
    sed -i 's/@RUNTIME_ROOTFS@/\/xbrother/g' "${MAINPATH}/config"/*.json
    sed -i 's/@LOGPATH@/\/xbrother\/log/g' "${MAINPATH}/config"/*.json
    sed -i 's/@QUEUEFILE@/\/xbrother\/data\/queue/g' "${MAINPATH}/config"/*.json
    sed -i 's/@QUEUECONF@/\/xbrother\/data\/queue\/config/g' "${MAINPATH}/config"/*.json
    sed -i 's/@RDBPATH@/\/xbrother\/data\/db/g' "${MAINPATH}/config"/*.json
    sed -i 's/@TFCARD@/\/xbrother\/data\/tfcard/g' "${MAINPATH}/config"/*.json
    sed -i 's/@TSDBPATH@/\/xbrother\/data\/tsdb/g' "${MAINPATH}/config"/*.json
    sed -i 's/@DATAPATH@/\/xbrother\/data/g' "${MAINPATH}/config"/*.json
    echo "✅ 占位符已替换"
else
    echo "✅ 配置文件无占位符"
fi

# 验证 JSON 格式
echo ""
echo "验证 JSON 格式:"
if command -v python3 >/dev/null 2>&1; then
    if python3 -m json.tool "${SVRCONF}" >/dev/null 2>&1; then
        echo "✅ xboard.json 格式正确"
    else
        echo "❌ xboard.json 格式错误"
    fi
    
    if python3 -m json.tool "${ENVCONF}" >/dev/null 2>&1; then
        echo "✅ env.json 格式正确"
    else
        echo "❌ env.json 格式错误"
    fi
else
    echo "⚠️  python3 不可用，跳过 JSON 验证"
fi

echo ""

# 6. 检查系统资源
echo "💻 5. 检查系统资源..."
echo "内存使用:"
free -h | head -2
echo ""
echo "磁盘空间:"
df -h | grep -E "(xbrother|opt|root)" || echo "未找到相关目录"
echo ""
echo "CPU 负载:"
uptime
echo ""

# 7. 检查端口占用
echo "🌐 6. 检查端口占用..."
echo "检查关键端口:"
for port in 6101 6500 6211; do
    if netstat -tlnp 2>/dev/null | grep ":$port " >/dev/null; then
        echo "⚠️  端口 $port 被占用:"
        netstat -tlnp | grep ":$port "
    else
        echo "✅ 端口 $port 可用"
    fi
done
echo ""

# 8. 手动启动
echo "🚀 7. 手动启动 xboard.v2..."
echo "启动命令: ${SVRBIN} -f ${SVRCONF} -e ${ENVCONF}"
echo "按 Ctrl+C 停止"
echo ""

# 切换到主目录
cd "${MAINPATH}"

# 启动程序（移除不支持的 --log-level 参数）
"${SVRBIN}" -f config/xboard.json -e config/env.json
