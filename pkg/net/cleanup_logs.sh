#!/bin/bash

# Traceroute 日志清理脚本
# 用于管理和清理traceroute日志文件

echo "========================================"
echo "Traceroute 日志清理工具"
echo "========================================"
echo ""

LOG_DIR="/opt/log"
CURRENT_LOG="$LOG_DIR/traceroute.log"
BACKUP_PATTERN="$LOG_DIR/traceroute_*.log"

# 检查日志目录是否存在
if [ ! -d "$LOG_DIR" ]; then
    echo "错误: 日志目录不存在: $LOG_DIR"
    exit 1
fi

# 显示当前日志文件信息
echo "1. 当前日志文件状态:"
echo "----------------------------------------"
if [ -f "$CURRENT_LOG" ]; then
    LOG_SIZE=$(stat -f%z "$CURRENT_LOG" 2>/dev/null || stat -c%s "$CURRENT_LOG" 2>/dev/null)
    LOG_SIZE_MB=$(echo "scale=2; $LOG_SIZE / 1024 / 1024" | bc 2>/dev/null || echo "N/A")
    echo "文件: $CURRENT_LOG"
    echo "大小: ${LOG_SIZE_MB}MB / 10MB"
    echo "修改时间: $(stat -f%Sm "$CURRENT_LOG" 2>/dev/null || stat -c%y "$CURRENT_LOG" 2>/dev/null)"
else
    echo "当前日志文件不存在"
fi

echo ""

# 显示历史日志文件
echo "2. 历史日志文件:"
echo "----------------------------------------"
BACKUP_FILES=$(ls -1 $BACKUP_PATTERN 2>/dev/null)
if [ -n "$BACKUP_FILES" ]; then
    ls -lh $BACKUP_PATTERN 2>/dev/null | awk '{print $9, "("$5")"}'
    
    # 统计总大小
    TOTAL_SIZE=$(ls -l $BACKUP_PATTERN 2>/dev/null | awk '{sum+=$5} END {print sum}')
    if [ -n "$TOTAL_SIZE" ]; then
        TOTAL_SIZE_MB=$(echo "scale=2; $TOTAL_SIZE / 1024 / 1024" | bc 2>/dev/null || echo "N/A")
        echo ""
        echo "历史日志总大小: ${TOTAL_SIZE_MB}MB"
    fi
else
    echo "没有历史日志文件"
fi

echo ""
echo "========================================"
echo "3. 清理选项:"
echo "========================================"
echo "1) 清理30天前的日志"
echo "2) 清理60天前的日志"
echo "3) 清理90天前的日志"
echo "4) 压缩所有历史日志"
echo "5) 清理所有历史日志（保留当前）"
echo "6) 查看日志文件列表"
echo "0) 退出"
echo ""
read -p "请选择操作 [0-6]: " choice

case $choice in
    1)
        echo ""
        echo "清理30天前的日志文件..."
        DELETED=$(find $LOG_DIR -name "traceroute_*.log" -mtime +30 2>/dev/null)
        if [ -n "$DELETED" ]; then
            echo "将要删除:"
            echo "$DELETED"
            read -p "确认删除? [y/N]: " confirm
            if [ "$confirm" = "y" ] || [ "$confirm" = "Y" ]; then
                find $LOG_DIR -name "traceroute_*.log" -mtime +30 -delete
                echo "✓ 删除完成"
            else
                echo "取消操作"
            fi
        else
            echo "没有30天前的日志文件"
        fi
        ;;
    2)
        echo ""
        echo "清理60天前的日志文件..."
        DELETED=$(find $LOG_DIR -name "traceroute_*.log" -mtime +60 2>/dev/null)
        if [ -n "$DELETED" ]; then
            echo "将要删除:"
            echo "$DELETED"
            read -p "确认删除? [y/N]: " confirm
            if [ "$confirm" = "y" ] || [ "$confirm" = "Y" ]; then
                find $LOG_DIR -name "traceroute_*.log" -mtime +60 -delete
                echo "✓ 删除完成"
            else
                echo "取消操作"
            fi
        else
            echo "没有60天前的日志文件"
        fi
        ;;
    3)
        echo ""
        echo "清理90天前的日志文件..."
        DELETED=$(find $LOG_DIR -name "traceroute_*.log" -mtime +90 2>/dev/null)
        if [ -n "$DELETED" ]; then
            echo "将要删除:"
            echo "$DELETED"
            read -p "确认删除? [y/N]: " confirm
            if [ "$confirm" = "y" ] || [ "$confirm" = "Y" ]; then
                find $LOG_DIR -name "traceroute_*.log" -mtime +90 -delete
                echo "✓ 删除完成"
            else
                echo "取消操作"
            fi
        else
            echo "没有90天前的日志文件"
        fi
        ;;
    4)
        echo ""
        echo "压缩所有历史日志文件..."
        if [ -n "$(ls $BACKUP_PATTERN 2>/dev/null)" ]; then
            gzip $BACKUP_PATTERN
            echo "✓ 压缩完成"
            echo "压缩后的文件:"
            ls -lh $LOG_DIR/traceroute_*.log.gz 2>/dev/null
        else
            echo "没有历史日志文件需要压缩"
        fi
        ;;
    5)
        echo ""
        echo "清理所有历史日志文件（保留当前日志）..."
        if [ -n "$(ls $BACKUP_PATTERN 2>/dev/null)" ]; then
            echo "将要删除:"
            ls -lh $BACKUP_PATTERN
            echo ""
            read -p "确认删除所有历史日志? [y/N]: " confirm
            if [ "$confirm" = "y" ] || [ "$confirm" = "Y" ]; then
                rm -f $BACKUP_PATTERN
                echo "✓ 删除完成"
            else
                echo "取消操作"
            fi
        else
            echo "没有历史日志文件"
        fi
        ;;
    6)
        echo ""
        echo "所有traceroute日志文件:"
        ls -lh $LOG_DIR/traceroute*.log* 2>/dev/null || echo "没有日志文件"
        ;;
    0)
        echo "退出"
        exit 0
        ;;
    *)
        echo "无效的选择"
        exit 1
        ;;
esac

echo ""
echo "========================================"
echo "操作完成"
echo "========================================"

