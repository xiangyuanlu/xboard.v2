# IEC61850独立采集程序

## 简介

这是一个独立的IEC61850设备采集程序，模仿采集器的实现方式，专门用于采集单个或多个IEC61850设备的数据。

## 功能特性

- 支持单网/双网IEC61850设备连接
- 自动采集设备测点数据
- 支持报告(Report)和读取(Read)两种采集方式
- 实时输出采集到的测点值
- 支持设备状态监控

## 编译

在项目根目录执行：

```bash
cd xboard.v2
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make iec61850_collector
```

## 使用方法

### 基本用法

```bash
./iec61850_collector -i <设备IP> -n <IED实例名> [选项]
```

### 参数说明

- `-i, --ip`: 设备IP地址（必需）
- `-p, --port`: 设备端口（默认: 102）
- `-n, --instance`: IED实例名（必需，如：IED1）
- `-r, --resource_id`: 资源ID（默认: iec61850_device_001）
- `-f, --cfg`: 配置文件路径（暂未使用）
- `-v, --version`: 显示版本信息

### 使用示例

```bash
# 连接单个设备
./iec61850_collector -i 192.168.1.100 -n IED1

# 指定端口和资源ID
./iec61850_collector -i 192.168.1.100 -p 102 -n IED1 -r device_001

# 查看版本
./iec61850_collector --version
```

## 配置说明

### 设备参数

程序通过命令行参数配置设备连接信息：

- **IP地址**: 设备的IP地址
- **端口**: MMS端口，默认102
- **实例名**: IED实例名称，如"IED1"
- **时区**: 默认使用东八区(8)

### 传输参数格式

```
ip1=<主IP>;ip2=<备IP>;port=<端口>
```

### 协议参数格式

```
instance=<实例名>;timezone=<时区>;localpath=<录波路径>
```

## 输出说明

程序会输出以下信息：

1. **设备状态**: 设备的通信状态（正常/通信错误等）
2. **测点值**: 采集到的测点数据，包括：
   - 测点ID
   - 测点值
   - 测点状态
   - 品质码

## 日志

日志文件保存在 `./logs/` 目录下：

- `iec61850_collector.log`: 运行日志
- `debug.log`: 调试日志
- `info.log`: 信息日志
- `error.log`: 错误日志

## 停止程序

使用 `Ctrl+C` 或发送 `SIGTERM` 信号：

```bash
kill -TERM <进程ID>
```

## 注意事项

1. 确保设备网络可达
2. 确保设备已配置正确的IED实例名
3. 程序需要读取设备模板配置，确保模板文件存在
4. 首次运行可能需要等待设备连接建立

## 扩展开发

如需扩展功能，可以修改 `main.cpp` 中的：

1. `OnSpotValueChanged`: 自定义测点值处理逻辑
2. `CreateBoardInfo`: 自定义设备信息创建逻辑
3. 主循环: 添加其他业务逻辑

## 依赖

- libiec61850库
- xboard.v2基础库
- 日志库
- 配置库
