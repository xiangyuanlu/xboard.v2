#!/bin/bash
# xlinks 插件快速测试脚本 - 使用本地 Mosquitto

set -e

echo "╔══════════════════════════════════════════════════════════════╗"
echo "║          xlinks 插件 MQTT 快速测试环境                        ║"
echo "╚══════════════════════════════════════════════════════════════╝"
echo ""

# 配置变量
MQTT_HOST="localhost"
MQTT_PORT="1883"
GATEWAY_ID="AU02-001"
DEVICE_ID="device-001"

# 检查 Mosquitto 是否已安装
if ! command -v mosquitto &> /dev/null; then
    echo "⚠️  Mosquitto 未安装"
    echo ""
    echo "安装命令:"
    echo "  Ubuntu/Debian: sudo apt-get install -y mosquitto mosquitto-clients"
    echo "  CentOS/RHEL:   sudo yum install -y mosquitto mosquitto-clients"
    echo "  Docker:        docker run -d -p 1883:1883 eclipse-mosquitto"
    exit 1
fi

# 检查 Mosquitto 是否运行
if ! pgrep -x "mosquitto" > /dev/null; then
    echo "⚠️  Mosquitto 未运行，尝试启动..."
    sudo systemctl start mosquitto 2>/dev/null || {
        echo "❌ 无法启动 Mosquitto，请手动启动"
        exit 1
    }
    sleep 2
fi

# 检查端口是否监听
if ! nc -z $MQTT_HOST $MQTT_PORT 2>/dev/null; then
    echo "❌ Mosquitto 端口 $MQTT_PORT 未监听"
    echo "检查命令: sudo netstat -tlnp | grep $MQTT_PORT"
    exit 1
fi

echo "✅ Mosquitto 运行正常: $MQTT_HOST:$MQTT_PORT"
echo ""

# 菜单选择
show_menu() {
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo "  测试选项:"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo "  1) 监控所有 xlinks topic"
    echo "  2) 模拟网关上线"
    echo "  3) 模拟属性上报"
    echo "  4) 发送网关属性写入命令"
    echo "  5) 发送子设备属性写入命令"
    echo "  6) 连续测试（自动化）"
    echo "  7) 查看 Mosquitto 日志"
    echo "  8) 清空 Mosquitto 持久化数据"
    echo "  0) 退出"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo -n "请选择 [0-8]: "
}

# 1. 监控所有 xlinks topic
monitor_topics() {
    echo ""
    echo "🔍 监控所有 xlinks topic (按 Ctrl+C 退出)"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    mosquitto_sub -h $MQTT_HOST -p $MQTT_PORT -t '/xlinks-iot/#' -v | while read line; do
        timestamp=$(date '+%Y-%m-%d %H:%M:%S.%3N')
        echo "[$timestamp] $line"
    done
}

# 2. 模拟网关上线
simulate_online() {
    echo ""
    echo "📡 模拟网关上线"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    
    TIMESTAMP=$(date +%s)
    MESSAGE=$(cat <<EOF
{
    "deviceId": "$GATEWAY_ID",
    "timestamp": $TIMESTAMP
}
EOF
)
    
    echo "Topic:   /xlinks-iot/$GATEWAY_ID/online"
    echo "Payload: $MESSAGE"
    echo ""
    
    mosquitto_pub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/online" \
        -m "$MESSAGE"
    
    echo "✅ 上线消息已发送"
    echo ""
}

# 3. 模拟属性上报
simulate_property_report() {
    echo ""
    echo "📊 模拟属性上报"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    
    TIMESTAMP=$(date +%s)
    TEMPERATURE=$(awk -v min=20 -v max=30 'BEGIN{srand(); print min+rand()*(max-min)}')
    HUMIDITY=$(awk -v min=40 -v max=80 'BEGIN{srand(); print min+rand()*(max-min)}')
    
    MESSAGE=$(cat <<EOF
{
    "deviceId": "$GATEWAY_ID",
    "properties": {
        "temperature": $TEMPERATURE,
        "humidity": $HUMIDITY,
        "status": 1
    },
    "timestamp": $TIMESTAMP
}
EOF
)
    
    echo "Topic:   /xlinks-iot/$GATEWAY_ID/properties/report"
    echo "Payload: $MESSAGE"
    echo ""
    
    mosquitto_pub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/properties/report" \
        -m "$MESSAGE"
    
    echo "✅ 属性上报已发送"
    echo ""
}

# 4. 发送网关属性写入命令
send_gateway_write() {
    echo ""
    echo "📝 发送网关属性写入命令"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    
    MESSAGE_ID=$(date +%s)
    MESSAGE=$(cat <<EOF
{
    "messageId": "$MESSAGE_ID",
    "deviceId": "$GATEWAY_ID",
    "properties": {
        "output1": "1",
        "output2": "0",
        "relay1": "1"
    }
}
EOF
)
    
    echo "Topic:   /xlinks-iot/$GATEWAY_ID/properties/write"
    echo "Payload: $MESSAGE"
    echo "MessageId: $MESSAGE_ID"
    echo ""
    
    mosquitto_pub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/properties/write" \
        -m "$MESSAGE"
    
    echo "✅ 写入命令已发送"
    echo "等待响应..."
    echo ""
    
    # 订阅响应（等待 3 秒）
    timeout 3 mosquitto_sub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/properties/write/reply" \
        -v -C 1 2>/dev/null || echo "⏱️  响应超时（可能 xlinks 未运行）"
    
    echo ""
}

# 5. 发送子设备属性写入命令
send_device_write() {
    echo ""
    echo "📝 发送子设备属性写入命令"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    
    MESSAGE_ID=$(date +%s)
    MESSAGE=$(cat <<EOF
{
    "messageId": "$MESSAGE_ID",
    "deviceId": "$DEVICE_ID",
    "properties": {
        "temperature": "25.5",
        "humidity": "60",
        "switch": "on"
    }
}
EOF
)
    
    echo "Topic:   /xlinks-iot/$GATEWAY_ID/device/$DEVICE_ID/properties/write"
    echo "Payload: $MESSAGE"
    echo "MessageId: $MESSAGE_ID"
    echo ""
    
    mosquitto_pub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/device/$DEVICE_ID/properties/write" \
        -m "$MESSAGE"
    
    echo "✅ 写入命令已发送"
    echo "等待响应..."
    echo ""
    
    # 订阅响应（等待 3 秒）
    timeout 3 mosquitto_sub -h $MQTT_HOST -p $MQTT_PORT \
        -t "/xlinks-iot/$GATEWAY_ID/device/$DEVICE_ID/properties/write/reply" \
        -v -C 1 2>/dev/null || echo "⏱️  响应超时（可能 xlinks 未运行）"
    
    echo ""
}

# 6. 连续测试
continuous_test() {
    echo ""
    echo "🔄 连续测试模式（按 Ctrl+C 停止）"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo ""
    
    # 启动后台监控
    echo "启动监控..."
    mosquitto_sub -h $MQTT_HOST -p $MQTT_PORT -t '/xlinks-iot/#' -v | while read line; do
        timestamp=$(date '+%Y-%m-%d %H:%M:%S')
        echo "[$timestamp] 📥 $line"
    done &
    MONITOR_PID=$!
    
    sleep 2
    
    # 循环测试
    COUNT=1
    while true; do
        echo ""
        echo "━━━ 第 $COUNT 轮测试 ━━━"
        
        # 上线
        echo "1️⃣  发送上线..."
        simulate_online > /dev/null
        sleep 2
        
        # 属性上报
        echo "2️⃣  发送属性上报..."
        simulate_property_report > /dev/null
        sleep 2
        
        # 网关属性写入
        echo "3️⃣  发送网关属性写入..."
        send_gateway_write > /dev/null
        sleep 2
        
        # 子设备属性写入
        echo "4️⃣  发送子设备属性写入..."
        send_device_write > /dev/null
        sleep 5
        
        COUNT=$((COUNT + 1))
    done
    
    # 清理
    kill $MONITOR_PID 2>/dev/null || true
}

# 7. 查看日志
view_logs() {
    echo ""
    echo "📋 查看 Mosquitto 日志"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo ""
    
    if [ -f /var/log/mosquitto/mosquitto.log ]; then
        sudo tail -50 /var/log/mosquitto/mosquitto.log
    else
        sudo journalctl -u mosquitto -n 50 --no-pager
    fi
    
    echo ""
}

# 8. 清空持久化数据
clean_persistence() {
    echo ""
    echo "🗑️  清空 Mosquitto 持久化数据"
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    echo ""
    
    read -p "确认清空持久化数据? (y/N): " confirm
    if [ "$confirm" != "y" ]; then
        echo "已取消"
        return
    fi
    
    echo "停止 Mosquitto..."
    sudo systemctl stop mosquitto
    
    echo "清空数据..."
    sudo rm -rf /var/lib/mosquitto/mosquitto.db
    
    echo "启动 Mosquitto..."
    sudo systemctl start mosquitto
    
    echo "✅ 清空完成"
    echo ""
}

# 主循环
while true; do
    show_menu
    read choice
    
    case $choice in
        1) monitor_topics ;;
        2) simulate_online ;;
        3) simulate_property_report ;;
        4) send_gateway_write ;;
        5) send_device_write ;;
        6) continuous_test ;;
        7) view_logs ;;
        8) clean_persistence ;;
        0) 
            echo ""
            echo "👋 再见！"
            exit 0
            ;;
        *)
            echo ""
            echo "❌ 无效选择，请重试"
            echo ""
            ;;
    esac
    
    echo ""
    read -p "按 Enter 继续..."
    echo ""
done

