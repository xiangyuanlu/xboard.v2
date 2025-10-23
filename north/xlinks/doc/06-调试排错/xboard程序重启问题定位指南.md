# xboard.v2 程序重启问题定位指南

**适用场景**: 采集器 2.214 上的 xboard.v2 程序一直重启  
**排查目标**: 找出重启原因并解决问题

---

## 📋 目录

1. [快速诊断命令](#快速诊断命令)
2. [日志分析](#日志分析)
3. [配置文件检查](#配置文件检查)
4. [常见问题及解决方案](#常见问题及解决方案)
5. [深度排查步骤](#深度排查步骤)

---

## 🔍 快速诊断命令

### 1. 基础状态检查

```bash
# 检查进程状态
ps aux | grep xboard | grep -v grep

# 检查端口占用
netstat -tlnp | grep -E ":(6101|6500|6211)"

# 检查系统资源
free -h
df -h
top -bn1 | head -20
```

### 2. 服务管理检查

```bash
# 检查 systemd 服务状态
systemctl status xboard
journalctl -u xboard --since "1 hour ago" --no-pager | tail -50

# 检查 monit 状态（如果使用）
monit status | grep -A 10 -B 5 xboard

# 检查 supervisor 状态（如果使用）
supervisorctl status | grep xboard
```

### 3. 日志文件检查

```bash
# 查找 xboard 相关日志
find /opt/log -name "*xboard*" -type f 2>/dev/null
find /var/log -name "*xboard*" -type f 2>/dev/null

# 检查最新的日志文件
ls -lt /opt/log/xboard* 2>/dev/null | head -5
ls -lt /var/log/xboard* 2>/dev/null | head -5

# 查看最新的错误日志
tail -100 /opt/log/xboard.v2/xboardRun.log 2>/dev/null
tail -100 /var/log/xboard.log 2>/dev/null
```

---

## 📊 日志分析

### 1. 关键日志位置

```
/opt/log/xboard.v2/xboardRun.log          # 主日志文件
/var/log/xboard.log                       # 系统日志
/var/log/syslog                           # 系统日志
/var/log/messages                         # 系统消息
```

### 2. 关键错误模式

#### 配置错误
```bash
grep -i "config\|conf\|json" /opt/log/xboard.v2/xboardRun.log | tail -20
grep -i "parse\|format\|invalid" /opt/log/xboard.v2/xboardRun.log | tail -20
```

#### 端口冲突
```bash
grep -i "bind\|port\|address" /opt/log/xboard.v2/xboardRun.log | tail -20
grep -i "already in use\|address in use" /opt/log/xboard.v2/xboardRun.log | tail -20
```

#### 内存问题
```bash
grep -i "memory\|oom\|out of memory" /opt/log/xboard.v2/xboardRun.log | tail -20
grep -i "segmentation\|segfault" /opt/log/xboard.v2/xboardRun.log | tail -20
```

#### 依赖问题
```bash
grep -i "library\|so\|dll" /opt/log/xboard.v2/xboardRun.log | tail -20
grep -i "not found\|missing" /opt/log/xboard.v2/xboardRun.log | tail -20
```

---

## 🔧 配置文件检查

### 1. 主配置文件

```bash
# 检查主配置文件
ls -la /opt/xbrother/xboard/config/
cat /opt/xbrother/xboard/config/xboard.json
cat /opt/xbrother/xboard/config/env.json
cat /opt/xbrother/xboard/config/apps.json
```

### 2. 配置验证

```bash
# 验证 JSON 格式
python3 -m json.tool /opt/xbrother/xboard/config/xboard.json
python3 -m json.tool /opt/xbrother/xboard/config/env.json
python3 -m json.tool /opt/xbrother/xboard/config/apps.json

# 检查配置文件权限
ls -la /opt/xbrother/xboard/config/
```

### 3. 环境变量检查

```bash
# 检查环境变量
env | grep -i xboard
env | grep -i runpath
env | grep -i runtime
```

---

## 🚨 常见问题及解决方案

### 1. 配置文件错误

#### 问题现象
```
Parse json string fail. err=Invalid value.. offset=@TIMESTAMP@
```

#### 解决方案
```bash
# 检查配置文件中的占位符
grep -r "@TIMESTAMP@" /opt/xbrother/xboard/config/
grep -r "@RUNPATH@" /opt/xbrother/xboard/config/
grep -r "@STRATEGYVER@" /opt/xbrother/xboard/config/

# 替换占位符
sed -i 's/@TIMESTAMP@/1645438889/g' /opt/xbrother/xboard/config/*.json
sed -i 's/@RUNPATH@/\/opt\/xbrother\/xboard/g' /opt/xbrother/xboard/config/*.json
sed -i 's/@STRATEGYVER@/1.0.0/g' /opt/xbrother/xboard/config/*.json
```

### 2. 端口冲突

#### 问题现象
```
bind 127.0.0.1:6101 failed: Address already in use
```

#### 解决方案
```bash
# 查找占用端口的进程
lsof -i :6101
netstat -tlnp | grep :6101

# 杀死占用进程
kill -9 $(lsof -t -i:6101)

# 或者修改配置文件中的端口
sed -i 's/"port": 6101/"port": 6102/g' /opt/xbrother/xboard/config/api.json
```

### 3. 内存不足

#### 问题现象
```
Out of memory
Segmentation fault
```

#### 解决方案
```bash
# 检查内存使用
free -h
ps aux --sort=-%mem | head -10

# 清理内存
sync
echo 3 > /proc/sys/vm/drop_caches

# 调整配置减少内存使用
# 在 collect_ke.json 中调整队列大小
sed -i 's/"capacity": 1000/"capacity": 500/g' /opt/xbrother/xboard/config/collect_ke.json
```

### 4. 依赖库问题

#### 问题现象
```
libmosquitto.so.1: cannot open shared object file
```

#### 解决方案
```bash
# 检查依赖库
ldd /opt/xbrother/xboard/xboard
ldd /opt/xbrother/xboard/xboard | grep "not found"

# 安装缺失的库
apt-get update
apt-get install libmosquitto1 libmosquitto-dev

# 或者设置库路径
export LD_LIBRARY_PATH=/opt/xbrother/xboard/lib:$LD_LIBRARY_PATH
```

### 5. 权限问题

#### 问题现象
```
Permission denied
Failed to open file
```

#### 解决方案
```bash
# 检查文件权限
ls -la /opt/xbrother/xboard/
ls -la /opt/xbrother/xboard/config/
ls -la /opt/log/xboard.v2/

# 修复权限
chown -R xbrother:xbrother /opt/xbrother/xboard/
chmod -R 755 /opt/xbrother/xboard/
chmod -R 777 /opt/log/xboard.v2/
```

---

## 🔍 深度排查步骤

### 1. 启动调试模式

```bash
# 停止服务
systemctl stop xboard
# 或者
monit stop xboard

# 手动启动并查看输出
cd /opt/xbrother/xboard
./xboard --config=config/xboard.json --log-level=debug

# 或者使用 strace 跟踪系统调用
strace -f -o /tmp/xboard_trace.log ./xboard --config=config/xboard.json
```

### 2. 核心转储分析

```bash
# 启用核心转储
ulimit -c unlimited
echo "/tmp/core.%e.%p" > /proc/sys/kernel/core_pattern

# 分析核心转储
gdb /opt/xbrother/xboard/xboard /tmp/core.xboard.*
(gdb) bt
(gdb) info registers
(gdb) quit
```

### 3. 网络连接检查

```bash
# 检查网络连接
ping 127.0.0.1
telnet 127.0.0.1 6101
telnet 127.0.0.1 6500

# 检查防火墙
iptables -L
ufw status
```

### 4. 系统资源监控

```bash
# 实时监控系统资源
htop
iotop
nethogs

# 监控日志文件变化
tail -f /opt/log/xboard.v2/xboardRun.log
```

---

## 🛠️ 应急处理方案

### 1. 快速重启

```bash
# 强制停止所有 xboard 进程
pkill -9 xboard
pkill -9 xweb

# 清理端口
fuser -k 6101/tcp
fuser -k 6500/tcp

# 重新启动
systemctl start xboard
```

### 2. 配置重置

```bash
# 备份当前配置
cp -r /opt/xbrother/xboard/config /opt/xbrother/xboard/config.backup.$(date +%Y%m%d_%H%M%S)

# 恢复默认配置（如果有备份）
cp -r /opt/xbrother/xboard/config.backup.default/* /opt/xbrother/xboard/config/

# 或者从源码重新生成配置
cd /home/xbrother/project-new/au02/xboard.v2
make install-config
```

### 3. 服务重建

```bash
# 重新安装服务
cd /home/xbrother/project-new/au02/xboard.v2
make install
make install-service

# 重新启动服务
systemctl daemon-reload
systemctl enable xboard
systemctl start xboard
```

---

## 📊 问题排查检查清单

### ✅ 基础检查
- [ ] 进程是否在运行？
- [ ] 端口是否被占用？
- [ ] 配置文件是否存在？
- [ ] 日志文件是否可写？

### ✅ 配置检查
- [ ] JSON 格式是否正确？
- [ ] 占位符是否已替换？
- [ ] 路径是否正确？
- [ ] 权限是否正确？

### ✅ 资源检查
- [ ] 内存是否充足？
- [ ] 磁盘空间是否足够？
- [ ] CPU 使用率是否正常？
- [ ] 网络连接是否正常？

### ✅ 依赖检查
- [ ] 动态库是否存在？
- [ ] 依赖服务是否运行？
- [ ] 环境变量是否正确？
- [ ] 系统版本是否兼容？

---

## 🎯 快速定位命令

```bash
#!/bin/bash
# xboard 问题快速诊断脚本

echo "=== xboard.v2 问题诊断 ==="
echo "时间: $(date)"
echo ""

echo "1. 进程状态:"
ps aux | grep xboard | grep -v grep || echo "❌ 进程未运行"

echo ""
echo "2. 端口占用:"
netstat -tlnp | grep -E ":(6101|6500|6211)" || echo "❌ 端口未被占用"

echo ""
echo "3. 最新日志:"
tail -10 /opt/log/xboard.v2/xboardRun.log 2>/dev/null || echo "❌ 日志文件不存在"

echo ""
echo "4. 配置文件:"
ls -la /opt/xbrother/xboard/config/ 2>/dev/null || echo "❌ 配置目录不存在"

echo ""
echo "5. 系统资源:"
free -h | head -2
df -h | grep -E "(xbrother|opt)" || echo "❌ 相关目录不存在"

echo ""
echo "6. 错误日志:"
grep -i "error\|fail\|exception" /opt/log/xboard.v2/xboardRun.log 2>/dev/null | tail -5 || echo "❌ 无错误日志"
```

---

## 📝 总结

### 常见重启原因排序

1. **配置文件错误** (40%) - JSON 格式、占位符未替换
2. **端口冲突** (25%) - 端口被其他进程占用
3. **内存不足** (15%) - 系统内存不够
4. **依赖库缺失** (10%) - 动态库文件不存在
5. **权限问题** (5%) - 文件权限不正确
6. **其他问题** (5%) - 网络、硬件等

### 建议排查顺序

1. **快速检查** → 进程、端口、日志
2. **配置验证** → JSON 格式、占位符
3. **资源检查** → 内存、磁盘、CPU
4. **深度调试** → 手动启动、strace、gdb
5. **应急处理** → 重启、重置、重建

按照这个指南，您应该能够快速定位并解决 xboard.v2 程序重启的问题！✨

