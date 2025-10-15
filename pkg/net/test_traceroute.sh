#!/bin/bash

# Traceroute 测试脚本
# 用于编译和测试traceroute功能

set -e

echo "========================================"
echo "Traceroute 测试工具"
echo "========================================"
echo ""
echo "测试模式:"
echo "  1) 单线程测试（默认）"
echo "  2) 多线程测试"
echo ""
read -p "请选择测试模式 [1/2]: " test_mode
echo ""

# 检查是否是root用户
if [ "$EUID" -ne 0 ]; then 
    echo "警告: 此程序需要root权限运行"
    echo "正在尝试使用sudo..."
    if ! command -v sudo &> /dev/null; then
        echo "错误: sudo命令不可用，请以root身份运行此脚本"
        exit 1
    fi
fi

# 创建日志目录
echo "1. 创建日志目录..."
sudo mkdir -p /opt/log
sudo chmod 755 /opt/log
echo "   ✓ 日志目录已创建: /opt/log"

# 编译程序
echo ""
cd "$(dirname "$0")"

if [ "$test_mode" = "2" ]; then
    echo "2. 编译多线程测试程序..."
    g++ -o traceroute_mt_test traceroute_multithread_test.cpp traceroute.cpp -I../../ -std=c++11 -pthread -Wall
    
    if [ $? -eq 0 ]; then
        echo "   ✓ 编译成功"
    else
        echo "   ✗ 编译失败"
        exit 1
    fi
    
    # 运行多线程测试
    echo ""
    echo "3. 运行多线程traceroute测试..."
    echo ""
    
    NUM_THREADS="${1:-5}"
    
    if [ "$EUID" -ne 0 ]; then
        sudo ./traceroute_mt_test "$NUM_THREADS"
    else
        ./traceroute_mt_test "$NUM_THREADS"
    fi
else
    echo "2. 编译单线程测试程序..."
    g++ -o traceroute_test traceroute_example.cpp traceroute.cpp -I../../ -std=c++11 -Wall
    
    if [ $? -eq 0 ]; then
        echo "   ✓ 编译成功"
    else
        echo "   ✗ 编译失败"
        exit 1
    fi
    
    # 运行单线程测试
    echo ""
    echo "3. 运行单线程traceroute测试..."
    echo ""
    
    TARGET="${1:-www.baidu.com}"
    
    if [ "$EUID" -ne 0 ]; then
        sudo ./traceroute_test "$TARGET"
    else
        ./traceroute_test "$TARGET"
    fi
fi

# 显示日志信息
echo ""
echo "========================================"
echo "4. 日志文件信息:"
echo "========================================"
if [ -f /opt/log/traceroute.log ]; then
    LOG_SIZE=$(stat -f%z /opt/log/traceroute.log 2>/dev/null || stat -c%s /opt/log/traceroute.log 2>/dev/null)
    LOG_SIZE_MB=$(echo "scale=2; $LOG_SIZE / 1024 / 1024" | bc)
    echo "当前日志文件大小: ${LOG_SIZE_MB}MB / 10MB"
    
    # 列出所有日志文件
    echo ""
    echo "所有日志文件:"
    ls -lh /opt/log/traceroute*.log 2>/dev/null || echo "  仅有当前日志文件"
    
    echo ""
    echo "最近50行日志内容:"
    tail -n 50 /opt/log/traceroute.log
else
    echo "日志文件未创建"
fi

echo ""
echo "========================================"
echo "测试完成！"
echo "========================================"
echo "日志位置: /opt/log/traceroute.log"
echo "日志大小限制: 10MB (超过后自动轮转)"
echo ""
echo "常用命令:"
echo "  查看日志:   cat /opt/log/traceroute.log"
echo "  实时监控:   tail -f /opt/log/traceroute.log"
echo "  查看大小:   ls -lh /opt/log/traceroute*.log"
echo "  清理旧日志: find /opt/log -name 'traceroute_*.log' -mtime +30 -delete"
echo "========================================"

