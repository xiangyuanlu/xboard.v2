# Traceroute 网络诊断工具

## 功能概述

本模块实现了完整的traceroute（路由追踪）功能，用于诊断网络路径和检测路由问题。

## 实现特性

### 核心功能
- ✅ **ICMP协议实现**: 使用原始套接字和ICMP Echo请求
- ✅ **TTL递增机制**: 通过逐步增加TTL值来发现每一跳路由器
- ✅ **RTT计算**: 精确计算往返时间（毫秒级）
- ✅ **主机名解析**: 支持域名和IP地址输入
- ✅ **反向DNS查询**: 自动解析路由器的主机名
- ✅ **超时处理**: 2秒超时机制，处理无响应的路由器
- ✅ **日志记录**: 自动将所有探测信息保存到 `/opt/log/traceroute.log`
- ✅ **线程安全**: 支持多线程并发调用，日志记录完整不混淆

### 两种实现模式

#### 1. `traceroute(const std::string& target)`
**标准traceroute模式**
- 每跳发送3个探测包
- 显示多次测量的RTT值
- 适合需要详细统计信息的场景
- 输出格式类似于Unix/Linux的traceroute命令

**输出示例:**
```
1  192.168.1.1  1.234 ms  1.156 ms  1.089 ms
2  10.0.0.1  5.678 ms  5.432 ms  5.890 ms
3  203.0.113.1 (gateway.example.com)  15.234 ms  14.987 ms  15.123 ms
```

#### 2. `tracerouteByOrder(const std::string& target)`
**简化traceroute模式**
- 每跳只发送1个探测包
- 逐跳按顺序执行
- 更快速，适合快速诊断
- 显示是否到达目标

**输出示例:**
```
1  192.168.1.1  1.234 ms (router.local)
2  10.0.0.1  5.678 ms (gateway.isp.com)
3  203.0.113.1  15.234 ms (backbone.example.com) [目标已到达]
```

## 技术细节

### ICMP数据包结构
- **类型**: ICMP Echo Request (Type 8)
- **校验和**: 使用标准的Internet校验和算法
- **标识符**: 使用进程PID作为唯一标识
- **序列号**: 每个探测包使用不同的序列号

### 响应类型处理
- **ICMP_TIMXCEED** (Type 11): TTL超时，表示中间路由器
- **ICMP_ECHOREPLY** (Type 0): Echo回复，表示到达目标主机

### 网络参数
- **最大跳数**: 30跳
- **超时时间**: 2秒
- **数据包大小**: 64字节

## 日志功能

### 日志文件
所有traceroute探测信息会自动保存到：
- **路径**: `/opt/log/traceroute.log`
- **模式**: 追加模式（不会覆盖旧数据）
- **权限**: 自动创建目录（需要写权限）
- **大小限制**: 10MB（超过后自动轮转）
- **轮转策略**: 当日志文件达到10MB时，自动重命名为 `traceroute_YYYYMMDD_HHMMSS.log` 并创建新文件

### 日志格式
```
========================================
[2025-10-14 15:30:45.123] [线程:140325678901248] 开始跟踪路由到 www.baidu.com
========================================
目标地址: 220.181.38.148
1  192.168.1.1  1.234 ms  1.156 ms  1.089 ms (router.local) 192.168.1.1
2  10.0.0.1  5.678 ms  5.432 ms  5.890 ms (gateway.isp.com) 10.0.0.1
3  220.181.38.148  15.234 ms  14.987 ms  15.123 ms (www.baidu.com) 220.181.38.148
[2025-10-14 15:31:05.456] [线程:140325678901248] 跟踪完成
========================================
```

**说明**: 
- 每条记录包含线程ID标识，方便在多线程环境下追踪
- 每个线程的完整traceroute记录是连续的，不会被其他线程打断

### 日志特点
- ✅ **时间戳**: 精确到毫秒的时间记录
- ✅ **双输出**: 同时输出到控制台和日志文件
- ✅ **实时刷新**: 每行立即写入磁盘，避免数据丢失
- ✅ **自动创建**: 首次使用自动创建日志目录
- ✅ **错误记录**: 所有错误信息也会被记录
- ✅ **自动轮转**: 文件达到10MB时自动备份，防止日志文件过大
- ✅ **历史保留**: 轮转的日志文件按时间戳命名，方便追溯历史记录

### 日志轮转示例
当日志文件达到10MB时，会自动进行轮转：
```
/opt/log/traceroute.log                    # 当前日志文件 (10MB后轮转)
/opt/log/traceroute_20251014_153045.log    # 历史日志文件1
/opt/log/traceroute_20251014_160530.log    # 历史日志文件2
/opt/log/traceroute_20251014_163215.log    # 历史日志文件3
```

### 日志管理

#### 手动管理命令
```bash
# 查看当前日志文件大小
ls -lh /opt/log/traceroute.log

# 列出所有日志文件
ls -lh /opt/log/traceroute*.log

# 清理30天前的旧日志文件
find /opt/log -name "traceroute_*.log" -mtime +30 -delete

# 压缩旧日志文件以节省空间
gzip /opt/log/traceroute_*.log
```

#### 使用清理脚本（推荐）
提供了一个交互式清理脚本，方便管理日志文件：
```bash
cd xboard.v2/pkg/net
./cleanup_logs.sh
```

清理脚本功能：
- ✅ 查看当前和历史日志文件信息
- ✅ 按时间清理（30/60/90天前）
- ✅ 压缩历史日志文件
- ✅ 批量清理所有历史日志
- ✅ 交互式确认，安全可靠

## 使用方法

### 基本用法
```cpp
#include "pkg/net/traceroute.h"

// 标准模式 - 每跳3次探测
traceroute("www.google.com");

// 简化模式 - 每跳1次探测
tracerouteByOrder("8.8.8.8");
```

### 查看日志
```bash
# 查看完整日志
cat /opt/log/traceroute.log

# 实时监控日志
tail -f /opt/log/traceroute.log

# 查看最近的探测记录
tail -n 50 /opt/log/traceroute.log

# 按线程ID过滤日志
grep '线程:' /opt/log/traceroute.log

# 查看特定目标的日志
grep 'www.baidu.com' /opt/log/traceroute.log
```

### 编译示例程序

#### 基本测试程序
```bash
cd xboard.v2/pkg/net
g++ -o traceroute_test traceroute_example.cpp traceroute.cpp \
    -I../../ -std=c++11
```

#### 多线程测试程序
```bash
cd xboard.v2/pkg/net
g++ -o traceroute_mt_test traceroute_multithread_test.cpp traceroute.cpp \
    -I../../ -std=c++11 -pthread
```

### 运行要求
⚠️ **需要root权限**: 因为使用了原始套接字（SOCK_RAW）

#### 运行基本测试
```bash
sudo ./traceroute_test
sudo ./traceroute_test www.example.com
```

#### 运行多线程测试
```bash
# 默认5个线程
sudo ./traceroute_mt_test

# 指定线程数量（1-20）
sudo ./traceroute_mt_test 10
```

## 线程安全

### 设计说明
本模块专门针对多线程环境进行了优化，确保多个线程可以安全地并发调用traceroute函数。

### 线程安全机制

#### 1. **输出缓冲策略**
- 每个线程在内存中收集完整的traceroute输出
- 所有输出先写入线程局部的 `std::stringstream`
- 完成探测后一次性原子地写入日志文件

#### 2. **互斥锁保护**
```cpp
static std::mutex g_log_mutex;  // 全局互斥锁

void writeLogAtomic(const std::string& content) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    // 原子地写入日志文件
    ...
}
```

#### 3. **线程标识**
- 每条记录自动包含线程ID: `[线程:140325678901248]`
- 方便在日志中追踪特定线程的执行过程
- 使用 `std::this_thread::get_id()` 获取唯一线程标识

### 线程安全保证

✅ **保证项**:
- 每个线程的完整traceroute记录是连续的
- 不同线程的输出不会交叉混淆
- 日志文件写入是原子操作
- 支持任意数量的并发线程
- 日志文件轮转也是线程安全的

❌ **不保证项**:
- 不保证线程执行顺序（按实际完成时间写入）
- 不保证日志记录的时间顺序（可能后完成的先写入）

### 多线程使用示例

```cpp
#include "pkg/net/traceroute.h"
#include <thread>
#include <vector>

int main() {
    std::vector<std::thread> threads;
    
    // 创建多个线程并发执行traceroute
    threads.emplace_back([]{ tracerouteByOrder("www.baidu.com"); });
    threads.emplace_back([]{ tracerouteByOrder("www.google.com"); });
    threads.emplace_back([]{ tracerouteByOrder("www.qq.com"); });
    
    // 等待所有线程完成
    for (auto& t : threads) {
        t.join();
    }
    
    return 0;
}
```

### 验证线程安全

使用提供的多线程测试程序验证：
```bash
# 编译多线程测试程序
g++ -o traceroute_mt_test traceroute_multithread_test.cpp traceroute.cpp \
    -I../../ -std=c++11 -pthread

# 运行测试（10个并发线程）
sudo ./traceroute_mt_test 10

# 检查日志文件，确保每个线程的记录是完整连续的
cat /opt/log/traceroute.log

# 统计各线程的记录数
grep -o '线程:[0-9]*' /opt/log/traceroute.log | sort | uniq -c
```

### 性能考虑

**锁的粒度**:
- 锁只在最后写入文件时持有
- 网络探测过程不持有锁，完全并发
- 锁持有时间极短（仅文件写入操作）

**并发性能**:
- 多线程可以同时进行网络探测
- 只有日志写入时需要串行化
- 适合I/O密集型的网络诊断场景

## 错误处理

### 常见错误及解决方案

| 错误信息 | 原因 | 解决方案 |
|---------|------|---------|
| "创建socket失败 (需要root权限)" | 没有root权限 | 使用sudo运行 |
| "无法解析主机" | 域名解析失败 | 检查DNS配置或使用IP地址 |
| "设置TTL失败" | 系统不支持TTL设置 | 检查系统配置 |
| "* (超时)" | 路由器不响应ICMP | 正常现象，某些路由器配置为不响应 |
| "无法创建日志目录" | 没有写权限 | 使用sudo运行或修改/opt目录权限 |
| "无法打开日志文件" | 没有写权限 | 检查/opt/log目录权限 |

### 日志权限设置
```bash
# 创建日志目录并设置权限
sudo mkdir -p /opt/log
sudo chmod 755 /opt/log

# 如果需要非root用户写入日志
sudo chown $USER:$USER /opt/log
# 或者
sudo chmod 777 /opt/log
```

## 依赖项

### 系统库
- `<arpa/inet.h>` - IP地址转换
- `<netdb.h>` - 主机名解析
- `<netinet/in.h>` - Internet地址族
- `<netinet/ip_icmp.h>` - ICMP协议定义
- `<sys/socket.h>` - 套接字API

### 项目依赖
- `pkg/util/log/log.h` - 日志记录（ComError宏）

## 性能考虑

### 时间复杂度
- 标准模式: O(n * 3) where n = 跳数
- 简化模式: O(n) where n = 跳数
- 平均执行时间: 30-60秒（取决于网络延迟和跳数）

### 网络开销
- 每个探测包: 64字节
- 标准模式总流量: 最多 64 * 3 * 30 = 5.76 KB
- 简化模式总流量: 最多 64 * 30 = 1.92 KB

### 存储开销
- 每次标准traceroute记录: 约1-2KB（取决于跳数和主机名长度）
- 10MB日志文件可存储: 约5000-10000次traceroute记录
- 日志文件自动轮转: 防止单个文件过大
- 建议定期清理: 使用find命令删除或压缩旧日志文件

## 安全注意事项

1. **权限控制**: 仅授予可信用户root权限
2. **速率限制**: 避免频繁调用造成网络拥塞
3. **目标验证**: 建议对目标地址进行验证，避免扫描敏感网络
4. **防火墙**: 确保ICMP协议不被防火墙阻止

## 扩展功能建议

未来可以考虑添加的功能：
- [ ] UDP模式支持
- [ ] TCP SYN模式支持
- [ ] 自定义数据包大小
- [ ] 自定义超时时间
- [ ] AS号查询
- [ ] 地理位置信息
- [ ] JSON格式输出
- [ ] 并发探测优化

## 相关资源

- [RFC 792 - ICMP协议](https://tools.ietf.org/html/rfc792)
- [RFC 1122 - Internet主机要求](https://tools.ietf.org/html/rfc1122)
- [Traceroute原理详解](https://en.wikipedia.org/wiki/Traceroute)

## 作者与维护

如有问题或建议，请联系项目维护者。

