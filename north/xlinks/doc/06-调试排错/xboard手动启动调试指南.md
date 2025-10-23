# xboard.v2 手动启动调试指南

**目标**: 手动启动 xboard.v2 并查看详细输出，定位重启问题  
**适用**: 采集器 2.214 上的 xboard.v2 程序重启问题

---

## 📋 目录

1. [通过 xboardConsole 脚本分析启动命令](#通过-xboardconsole-脚本分析启动命令)
2. [停止自动服务](#停止自动服务)
3. [手动启动命令](#手动启动命令)
4. [输出分析](#输出分析)
5. [常见错误及解决方案](#常见错误及解决方案)
6. [调试技巧](#调试技巧)

---

## 🔍 通过 xboardConsole 脚本分析启动命令

### 1. 脚本分析

通过分析 `xboardConsole` 脚本，我们发现了以下关键信息：

```bash
# 脚本中的关键变量
SVRNAME="xboard.v2"
MAINPATH=                    # 空值，需要运行时设置
SVRBIN=${MAINPATH}/bin/${SVRNAME}    # /xbrother/app/xboard.v2/bin/xboard.v2
SVRCONF=${MAINPATH}/config/xboard.json  # /xbrother/app/xboard.v2/config/xboard.json
ENVCONF=${MAINPATH}/config/env.json      # /xbrother/app/xboard.v2/config/env.json
ARCH="x86"                    # 架构标识

# 环境变量设置
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

# 实际启动命令
do_start() {
    ${SVRBIN} -f ${SVRCONF} -e ${ENVCONF}
    echo "started ${SVRNAME} service"
}
```

### 2. 关键发现

#### 环境变量设置
```bash
# 库路径设置
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH

# STXXL 配置文件（用于北向失败队列）
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl
```

#### 架构相关进程查找
脚本根据 `ARCH` 变量使用不同的 `ps` 命令参数：
- `x86`: `awk '{print $2}'` (PID 在第2列)
- `arm/armv5/armv7l`: `awk '{print $1}'` (PID 在第1列)

#### 停止命令
```bash
# 发送 SIGTERM (15) 信号
kill -15 $pid
```

### 3. 完整的启动环境

基于脚本分析，完整的启动环境应该是：

```bash
# 设置主路径
MAINPATH="/xbrother/app/xboard.v2"

# 设置环境变量
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

# 启动命令
${MAINPATH}/bin/xboard.v2 -f ${MAINPATH}/config/xboard.json -e ${MAINPATH}/config/env.json
```

### 4. 调试时的完整环境设置

```bash
#!/bin/bash
# 完整的调试环境设置

# 1. 设置主路径
MAINPATH="/xbrother/app/xboard.v2"

# 2. 设置环境变量
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

# 3. 检查关键文件
echo "检查可执行文件:"
ls -la ${MAINPATH}/bin/xboard.v2

echo "检查配置文件:"
ls -la ${MAINPATH}/config/xboard.json
ls -la ${MAINPATH}/config/env.json
ls -la ${MAINPATH}/config/north_fail_queue.stxxl

echo "检查库文件:"
ls -la ${MAINPATH}/libs/

# 4. 检查依赖库
echo "检查依赖库:"
ldd ${MAINPATH}/bin/xboard.v2 | grep "not found"

# 5. 手动启动
echo "启动 xboard.v2..."
cd ${MAINPATH}
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug
```

---

## 🛑 停止自动服务

### 1. 停止 systemd 服务

```bash
# 停止 xboard 服务
sudo systemctl stop xboard

# 禁用自动启动（避免手动调试时被自动重启）
sudo systemctl disable xboard

# 确认服务已停止
systemctl status xboard
```

### 2. 停止 monit 监控（如果使用）

```bash
# 停止 monit 监控
sudo monit stop xboard

# 或者停止整个 monit
sudo systemctl stop monit
```

### 3. 清理现有进程（使用脚本逻辑）

```bash
# 使用脚本中的进程查找逻辑
ARCH="x86"  # 根据实际架构设置
if [ "${ARCH}" == "x86" ]; then
    pid=`ps -ef | grep "xboard.v2 -f.*xboard.json -e.*env.json" | grep -v "grep" | awk '{print $2}'`
else
    pid=`ps -ef | grep "xboard.v2 -f.*xboard.json -e.*env.json" | grep -v "grep" | awk '{print $1}'`
fi

# 发送 SIGTERM 信号（脚本使用的方式）
if [ -n "$pid" ]; then
    kill -15 $pid
    echo "已发送 SIGTERM 信号给进程 $pid"
else
    echo "未找到运行中的 xboard.v2 进程"
fi

# 强制清理（如果 SIGTERM 无效）
sudo pkill -9 xboard.v2
```

---

## 🚀 手动启动命令

### 1. 基础手动启动（基于脚本分析）

```bash
# 设置主路径
MAINPATH="/xbrother/app/xboard.v2"

# 设置环境变量（与脚本一致）
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

# 切换到目录
cd ${MAINPATH}

# 基础启动命令（与脚本完全一致）
./bin/xboard.v2 -f config/xboard.json -e config/env.json
```

### 2. 详细调试启动

```bash
# 设置环境变量
MAINPATH="/xbrother/app/xboard.v2"
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

cd ${MAINPATH}

# 启动并显示详细日志
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug --log-file=/tmp/xboard_debug.log

# 启动并输出到控制台
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug 2>&1 | tee /tmp/xboard_output.log
```

### 3. 分步启动（推荐）

```bash
# 设置主路径
MAINPATH="/xbrother/app/xboard.v2"

# 步骤1: 检查可执行文件
ls -la ${MAINPATH}/bin/xboard.v2
file ${MAINPATH}/bin/xboard.v2

# 步骤2: 检查配置文件
ls -la ${MAINPATH}/config/
cat ${MAINPATH}/config/xboard.json
cat ${MAINPATH}/config/env.json
ls -la ${MAINPATH}/config/north_fail_queue.stxxl

# 步骤3: 检查依赖库
ldd ${MAINPATH}/bin/xboard.v2

# 步骤4: 设置环境变量
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl

# 步骤5: 手动启动
cd ${MAINPATH}
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug
```

---

## 📊 输出分析

### 1. 正常启动输出示例

```
[INFO] xboard starting...
[INFO] Loading config from: config/xboard.json
[INFO] AppManager initialized
[INFO] Starting API App on 127.0.0.1:6101
[INFO] Starting Collect App
[INFO] Starting Process App
[INFO] Starting North App
[INFO] All apps started successfully
[INFO] xboard running...
```

### 2. 常见错误输出及含义

#### 配置文件错误
```
[ERROR] Parse json string fail. err=Invalid value.. offset=@TIMESTAMP@
```
**含义**: 配置文件中有未替换的占位符

#### 端口冲突
```
[ERROR] bind 127.0.0.1:6101 failed: Address already in use
```
**含义**: 端口 6101 被其他进程占用

#### 权限问题
```
[ERROR] Failed to open file /opt/log/xboard.v2/xboardRun.log: Permission denied
```
**含义**: 日志文件权限不足

#### 依赖库缺失
```
[ERROR] libmosquitto.so.1: cannot open shared object file: No such file or directory
```
**含义**: 缺少动态库文件

#### 内存不足
```
[ERROR] Out of memory
Segmentation fault
```
**含义**: 系统内存不足

---

## 🔧 常见错误及解决方案

### 1. 配置文件占位符未替换

#### 错误输出
```
[ERROR] Parse json string fail. err=Invalid value.. offset=@TIMESTAMP@
```

#### 解决方案
```bash
# 检查配置文件中的占位符
grep -r "@" /xbrother/app/xboard.v2/config/

# 替换占位符
sed -i 's/@TIMESTAMP@/1645438889/g' /xbrother/app/xboard.v2/config/*.json
sed -i 's/@RUNPATH@/\/xbrother\/app\/xboard.v2/g' /xbrother/app/xboard.v2/config/*.json
sed -i 's/@STRATEGYVER@/1.0.0/g' /xbrother/app/xboard.v2/config/*.json

# 验证 JSON 格式
python3 -m json.tool /xbrother/app/xboard.v2/config/xboard.json
python3 -m json.tool /xbrother/app/xboard.v2/config/env.json
```

### 2. 端口被占用

#### 错误输出
```
[ERROR] bind 127.0.0.1:6101 failed: Address already in use
```

#### 解决方案
```bash
# 查找占用端口的进程
sudo lsof -i :6101
sudo netstat -tlnp | grep :6101

# 杀死占用进程
sudo kill -9 $(sudo lsof -t -i:6101)

# 或者修改配置文件中的端口
sed -i 's/"port": 6101/"port": 6102/g' /xbrother/app/xboard.v2/config/api.json
```

### 3. 日志文件权限问题

#### 错误输出
```
[ERROR] Failed to open file /opt/log/xboard.v2/xboardRun.log: Permission denied
```

#### 解决方案
```bash
# 检查日志目录权限
ls -la /xbrother/log/xboard.v2/

# 修复权限
sudo chown -R xbrother:xbrother /xbrother/log/xboard.v2/
sudo chmod -R 755 /xbrother/log/xboard.v2/

# 或者创建日志目录
sudo mkdir -p /xbrother/log/xboard.v2/
sudo chown xbrother:xbrother /xbrother/log/xboard.v2/
```

### 4. 依赖库缺失

#### 错误输出
```
[ERROR] libmosquitto.so.1: cannot open shared object file: No such file or directory
```

#### 解决方案
```bash
# 检查缺失的库
ldd /xbrother/app/xboard.v2/bin/xboard.v2 | grep "not found"

# 安装缺失的库
sudo apt-get update
sudo apt-get install libmosquitto1 libmosquitto-dev

# 或者设置库路径
export LD_LIBRARY_PATH=/xbrother/app/xboard.v2/lib:$LD_LIBRARY_PATH
```

### 5. 内存不足

#### 错误输出
```
[ERROR] Out of memory
Segmentation fault
```

#### 解决方案
```bash
# 检查内存使用
free -h
ps aux --sort=-%mem | head -10

# 清理内存
sudo sync
sudo echo 3 > /proc/sys/vm/drop_caches

# 调整配置减少内存使用
sed -i 's/"capacity": 1000/"capacity": 500/g' /xbrother/app/xboard.v2/config/collect_ke.json
```

---

## 🔍 调试技巧

### 1. 使用 strace 跟踪系统调用

```bash
# 跟踪所有系统调用
strace -f -o /tmp/xboard_strace.log ./bin/xboard.v2 -f config/xboard.json -e config/env.json

# 只跟踪文件操作
strace -e trace=file -f -o /tmp/xboard_files.log ./bin/xboard.v2 -f config/xboard.json -e config/env.json

# 只跟踪网络操作
strace -e trace=network -f -o /tmp/xboard_network.log ./bin/xboard.v2 -f config/xboard.json -e config/env.json
```

### 2. 使用 gdb 调试

```bash
# 启用核心转储
ulimit -c unlimited

# 使用 gdb 启动
gdb ./bin/xboard.v2
(gdb) set args -f config/xboard.json -e config/env.json
(gdb) run
(gdb) bt  # 如果崩溃，查看调用栈
(gdb) quit
```

### 3. 使用 valgrind 检查内存问题

```bash
# 检查内存泄漏
valgrind --leak-check=full --show-leak-kinds=all ./bin/xboard.v2 -f config/xboard.json -e config/env.json

# 检查内存错误
valgrind --tool=memcheck ./bin/xboard.v2 -f config/xboard.json -e config/env.json
```

### 4. 分模块启动

```bash
# 只启动 API App
./bin/xboard.v2 -f config/xboard.json -e config/env.json --apps=api

# 只启动 Collect App
./bin/xboard.v2 -f config/xboard.json -e config/env.json --apps=collect

# 启动多个 App
./bin/xboard.v2 -f config/xboard.json -e config/env.json --apps=api,collect,process
```

---

## 📝 完整调试脚本

```bash
#!/bin/bash
# xboard 手动启动调试脚本

echo "=== xboard 手动启动调试 ==="
echo "时间: $(date)"
echo ""

# 1. 停止自动服务
echo "1. 停止自动服务..."
sudo systemctl stop xboard 2>/dev/null
sudo monit stop xboard 2>/dev/null
sudo pkill -9 xboard 2>/dev/null
echo "✅ 服务已停止"

# 2. 检查环境
echo ""
echo "2. 检查环境..."
echo "可执行文件: $(ls -la /xbrother/app/xboard.v2/bin/xboard.v2 2>/dev/null || echo '❌ 不存在')"
echo "配置文件: $(ls -la /xbrother/app/xboard.v2/config/ 2>/dev/null || echo '❌ 不存在')"
echo "依赖库: $(ldd /xbrother/app/xboard.v2/bin/xboard.v2 2>/dev/null | grep 'not found' || echo '✅ 正常')"

# 3. 设置环境变量
echo ""
echo "3. 设置环境变量..."
export LD_LIBRARY_PATH=/xbrother/app/xboard.v2/lib:$LD_LIBRARY_PATH
export RUNPATH=/xbrother/app/xboard.v2
echo "✅ 环境变量已设置"

# 4. 检查配置文件
echo ""
echo "4. 检查配置文件..."
if grep -q "@" /xbrother/app/xboard.v2/config/*.json 2>/dev/null; then
    echo "⚠️  发现未替换的占位符:"
    grep -r "@" /xbrother/app/xboard.v2/config/ 2>/dev/null
    echo "正在替换占位符..."
    sed -i 's/@TIMESTAMP@/1645438889/g' /xbrother/app/xboard.v2/config/*.json
    sed -i 's/@RUNPATH@/\/xbrother\/app\/xboard.v2/g' /xbrother/app/xboard.v2/config/*.json
    sed -i 's/@STRATEGYVER@/1.0.0/g' /xbrother/app/xboard.v2/config/*.json
    echo "✅ 占位符已替换"
else
    echo "✅ 配置文件正常"
fi

# 5. 手动启动
echo ""
echo "5. 手动启动 xboard..."
echo "启动命令: ./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug"
echo "按 Ctrl+C 停止"
echo ""

cd /xbrother/app/xboard.v2
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug
```

---

## 🎯 快速定位步骤

### 步骤1: 停止服务并清理
```bash
sudo systemctl stop xboard
sudo pkill -9 xboard
```

### 步骤2: 检查基础环境
```bash
ls -la /xbrother/app/xboard.v2/bin/xboard.v2
ldd /xbrother/app/xboard.v2/bin/xboard.v2 | grep "not found"
```

### 步骤3: 检查配置文件
```bash
grep -r "@" /xbrother/app/xboard.v2/config/
python3 -m json.tool /xbrother/app/xboard.v2/config/xboard.json
python3 -m json.tool /xbrother/app/xboard.v2/config/env.json
```

### 步骤4: 手动启动
```bash
cd /xbrother/app/xboard.v2
./bin/xboard.v2 -f config/xboard.json -e config/env.json --log-level=debug
```

### 步骤5: 分析输出
- 查看启动过程中的错误信息
- 注意崩溃时的最后几行输出
- 检查是否有特定的错误模式

---

## 📊 总结

通过手动启动 xboard.v2，您可以：

1. **实时查看错误信息** - 直接看到程序崩溃的原因
2. **控制启动参数** - 使用不同的调试选项
3. **逐步排查问题** - 分模块启动，定位问题模块
4. **使用调试工具** - strace、gdb、valgrind 等

按照这个指南，您应该能够快速定位采集器 2.214 上 xboard.v2 程序重启的根本原因！✨
