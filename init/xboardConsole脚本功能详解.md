# xboardConsole 脚本功能详解

**脚本位置**: `xboard.v2/init/xboardConsole`  
**主要功能**: xboard.v2 服务的启动、停止、重启管理  
**适用场景**: 采集器上的 xboard.v2 服务管理

---

## 📋 脚本结构分析

### 1. 环境设置
```bash
#!/bin/sh
export PATH=/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/bin:/usr/local/sbin
```
- 设置系统路径，确保命令可用
- 包含系统、用户和本地命令路径

### 2. 使用说明
```bash
USAGE="Usage: $0 {start|stop|restart|gitinfo|version}"
if [ $# -ne 1 ]; then
    echo $USAGE
    exit 1
fi
```
- 定义脚本用法说明
- 检查参数数量，必须提供1个参数
- 支持的命令：`start`, `stop`, `restart`, `gitinfo`, `version`

### 3. 关键变量定义
```bash
SVRNAME="xboard.v2"                    # 服务名称
MAINPATH=                              # 主路径（空值，需要运行时设置）
SVRBIN=${MAINPATH}/bin/${SVRNAME}      # 可执行文件路径
SVRCONF=${MAINPATH}/config/xboard.json # 主配置文件
ENVCONF=${MAINPATH}/config/env.json    # 环境配置文件
ARCH="x86"                             # 架构标识
```

### 4. 环境变量设置
```bash
export LD_LIBRARY_PATH=${MAINPATH}/libs:$LD_LIBRARY_PATH
export STXXLCFG=${MAINPATH}/config/north_fail_queue.stxxl
```
- **LD_LIBRARY_PATH**: 设置动态库搜索路径
- **STXXLCFG**: 设置 STXXL 队列配置文件路径

---

## 🚀 核心功能详解

### 1. 启动功能 (`do_start`)
```bash
do_start() {
    ${SVRBIN} -f ${SVRCONF} -e ${ENVCONF}
    echo "started ${SVRNAME} service"
}
```
**功能**:
- 启动 xboard.v2 服务
- 使用 `-f` 参数指定主配置文件 (`xboard.json`)
- 使用 `-e` 参数指定环境配置文件 (`env.json`)
- 输出启动成功信息

**启动命令格式**:
```bash
/xbrother/app/xboard.v2/bin/xboard.v2 -f /xbrother/app/xboard.v2/config/xboard.json -e /xbrother/app/xboard.v2/config/env.json
```

### 2. 停止功能 (`do_stop`)
```bash
do_stop() {
    # 根据架构使用不同的进程查找方式
    if [ -z "${ARCH}" ]; then
        pid=`ps -ef | grep "${SVRNAME} -f ${SVRCONF} -e ${ENVCONF}" | grep -v "grep" | awk '{print $2}'`
    elif [ "${ARCH}" == "arm" ]; then
        pid=`ps -ef | grep "${SVRNAME} -f ${SVRCONF} -e ${ENVCONF}" | grep -v "grep" | awk '{print $1}'`
    elif [ "${ARCH}" == "armv5" ]; then
        pid=`ps -ef | grep "${SVRNAME} -f ${SVRCONF} -e ${ENVCONF}" | grep -v "grep" | awk '{print $1}'`
    elif [ "${ARCH}" == "armv7l" ]; then
        pid=`ps -ef | grep "${SVRNAME} -f ${SVRCONF} -e ${ENVCONF}" | grep -v "grep" | awk '{print $1}'`
    else
        pid=`ps -ef | grep "${SVRNAME} -f ${SVRCONF} -e ${ENVCONF}" | grep -v "grep" | awk '{print $2}'`
    fi

    if [ -n $pid ]; then
        kill -15 $pid
    fi
    echo "stopped ${SVRNAME} service"
}
```

**功能**:
- 查找运行中的 xboard.v2 进程
- 根据架构使用不同的 PID 提取方式
- 发送 SIGTERM (15) 信号优雅停止进程
- 输出停止成功信息

**架构差异**:
- **x86**: PID 在第2列 (`awk '{print $2}'`)
- **arm/armv5/armv7l**: PID 在第1列 (`awk '{print $1}'`)

### 3. 版本信息功能 (`show_version`)
```bash
show_version() {
    ${SVRBIN} -v
}
```
**功能**:
- 显示 xboard.v2 的版本信息
- 调用可执行文件的 `-v` 参数

### 4. Git信息功能 (`show_gitinfo`)
```bash
show_gitinfo() {
    ${SVRBIN} -g
}
```
**功能**:
- 显示 xboard.v2 的 Git 信息
- 调用可执行文件的 `-g` 参数

---

## 🔧 使用示例

### 基本用法
```bash
# 启动服务
./xboardConsole start

# 停止服务
./xboardConsole stop

# 重启服务
./xboardConsole restart

# 查看版本
./xboardConsole version

# 查看Git信息
./xboardConsole gitinfo
```

### 实际使用场景
```bash
# 在采集器上使用
cd /xbrother/app/xboard.v2
MAINPATH="/xbrother/app/xboard.v2" ./init/xboardConsole start
```

---

## ⚙️ 配置要求

### 1. 环境变量
- **MAINPATH**: 必须设置为 xboard.v2 的安装路径
- **ARCH**: 根据实际架构设置 (x86/arm/armv5/armv7l)

### 2. 文件结构
```
${MAINPATH}/
├── bin/xboard.v2              # 可执行文件
├── config/
│   ├── xboard.json           # 主配置文件
│   ├── env.json              # 环境配置文件
│   └── north_fail_queue.stxxl # STXXL 队列配置
└── libs/                     # 动态库目录
```

### 3. 权限要求
- 脚本需要有执行权限
- 对配置文件和可执行文件有读取权限
- 对日志目录有写入权限

---

## 🎯 设计特点

### 1. 跨架构支持
- 支持 x86、ARM、ARMv5、ARMv7l 架构
- 根据架构自动调整进程查找方式

### 2. 优雅停止
- 使用 SIGTERM 信号而不是 SIGKILL
- 允许程序进行清理工作

### 3. 环境隔离
- 设置独立的库路径和环境变量
- 避免与系统其他程序冲突

### 4. 错误处理
- 检查参数数量
- 提供使用说明
- 输出操作结果

---

## 🔍 故障排查

### 1. 常见问题
- **MAINPATH 未设置**: 导致路径错误
- **权限不足**: 无法启动或停止服务
- **配置文件缺失**: 启动失败
- **架构不匹配**: 进程查找失败

### 2. 调试方法
```bash
# 检查环境变量
echo $MAINPATH
echo $ARCH

# 检查文件存在性
ls -la ${MAINPATH}/bin/xboard.v2
ls -la ${MAINPATH}/config/xboard.json

# 手动测试启动
${MAINPATH}/bin/xboard.v2 -f ${MAINPATH}/config/xboard.json -e ${MAINPATH}/config/env.json
```

---

## 📊 总结

`xboardConsole` 是一个功能完整的服务管理脚本，具有以下特点：

✅ **功能完整**: 支持启动、停止、重启、版本查询  
✅ **跨架构**: 支持多种 CPU 架构  
✅ **环境隔离**: 独立的环境变量和库路径  
✅ **优雅管理**: 使用标准信号进行进程管理  
✅ **错误处理**: 完善的参数检查和错误提示  

这个脚本是 xboard.v2 服务管理的核心工具，为采集器提供了统一的服务控制接口。
