#!/bin/bash
# 修复设备上 xlinks 的 MQTT 服务器地址

set -e

echo "╔══════════════════════════════════════════════════════════════╗"
echo "║         修复设备上 xlinks 的 MQTT 服务器地址                  ║"
echo "╚══════════════════════════════════════════════════════════════╝"
echo ""

# 配置变量
DEVICE_IP="${1:-}"
MQTT_SERVER="${2:-192.168.33.240:1883}"
DB_PATH="/opt/xbrother/xboard.v2/config/data/xboard.db"

if [ -z "$DEVICE_IP" ]; then
    echo "用法: $0 <设备IP> [MQTT服务器地址]"
    echo ""
    echo "示例:"
    echo "  $0 192.168.2.100"
    echo "  $0 192.168.2.100 192.168.33.240:1883"
    echo ""
    exit 1
fi

echo "设备 IP: $DEVICE_IP"
echo "MQTT 服务器: $MQTT_SERVER"
echo ""

# 1. 检查设备连接
echo "1️⃣  检查设备连接..."
if ! ssh -o ConnectTimeout=5 root@$DEVICE_IP "echo '连接成功'" 2>/dev/null; then
    echo "❌ 无法连接到设备 $DEVICE_IP"
    echo "请检查:"
    echo "  - 设备是否在线"
    echo "  - IP 地址是否正确"
    echo "  - SSH 服务是否运行"
    exit 1
fi
echo "✅ 设备连接正常"
echo ""

# 2. 检查数据库
echo "2️⃣  检查 xlinks 配置..."
CURRENT_CONFIG=$(ssh root@$DEVICE_IP "sqlite3 $DB_PATH \"SELECT json_extract(option, '$.target'), json_extract(option, '$.protocol'), json_extract(option, '$.enable') FROM north WHERE json_extract(option, '$.protocol') = 'xlinks';\" 2>/dev/null" || echo "")

if [ -z "$CURRENT_CONFIG" ]; then
    echo "⚠️  未找到 xlinks 配置"
    echo ""
    echo "可能原因:"
    echo "  1. xlinks 插件未安装"
    echo "  2. xlinks 实例未创建"
    echo "  3. protocol 字段不是 'xlinks'"
    echo ""
    echo "请先在 Web 界面创建 xlinks 实例"
    exit 1
fi

echo "当前配置:"
echo "$CURRENT_CONFIG"
echo ""

# 3. 备份数据库
echo "3️⃣  备份数据库..."
ssh root@$DEVICE_IP "cp $DB_PATH ${DB_PATH}.bak.$(date +%Y%m%d_%H%M%S)"
echo "✅ 备份完成"
echo ""

# 4. 更新 MQTT 地址
echo "4️⃣  更新 MQTT 服务器地址..."
ssh root@$DEVICE_IP "python3" <<EOF
import sqlite3
import json

db_path = "$DB_PATH"
mqtt_server = "$MQTT_SERVER"

conn = sqlite3.connect(db_path)
cursor = conn.cursor()

# 查找 xlinks 配置
cursor.execute(
    "SELECT id, option FROM north WHERE json_extract(option, '\$.protocol') = 'xlinks'"
)
rows = cursor.fetchall()

if not rows:
    print("❌ 未找到 xlinks 配置")
    exit(1)

for config_id, option_json in rows:
    option = json.loads(option_json)
    
    old_target = option.get('target', 'NONE')
    option['target'] = mqtt_server
    
    # 确保 enable 为 1
    if 'enable' not in option or option['enable'] == 0:
        option['enable'] = 1
        print(f"✅ 已启用 xlinks")
    
    # 更新数据库
    new_option_json = json.dumps(option)
    cursor.execute(
        "UPDATE north SET option = ? WHERE id = ?",
        (new_option_json, config_id)
    )
    
    print(f"✅ 更新成功:")
    print(f"   ID: {config_id}")
    print(f"   旧地址: {old_target}")
    print(f"   新地址: {mqtt_server}")

conn.commit()
conn.close()
EOF

if [ $? -ne 0 ]; then
    echo "❌ 更新失败"
    exit 1
fi
echo ""

# 5. 重启 xboard
echo "5️⃣  重启 xboard 服务..."
ssh root@$DEVICE_IP "systemctl restart xboard"
sleep 3

if ssh root@$DEVICE_IP "systemctl is-active --quiet xboard"; then
    echo "✅ xboard 服务运行正常"
else
    echo "❌ xboard 服务启动失败"
    echo "查看日志: ssh root@$DEVICE_IP journalctl -u xboard -n 50"
    exit 1
fi
echo ""

# 6. 验证配置
echo "6️⃣  验证配置..."
NEW_CONFIG=$(ssh root@$DEVICE_IP "sqlite3 $DB_PATH \"SELECT json_extract(option, '$.target'), json_extract(option, '$.enable') FROM north WHERE json_extract(option, '$.protocol') = 'xlinks';\"")
echo "新配置: $NEW_CONFIG"
echo ""

# 7. 查看日志
echo "7️⃣  查看 xlinks 日志（最近10行）..."
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
ssh root@$DEVICE_IP "journalctl -u xboard | grep -i xlinks | tail -10"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo ""

echo "╔══════════════════════════════════════════════════════════════╗"
echo "║                      修复完成                                 ║"
echo "╚══════════════════════════════════════════════════════════════╝"
echo ""
echo "✅ MQTT 服务器地址已更新为: $MQTT_SERVER"
echo "✅ xboard 服务已重启"
echo ""
echo "下一步测试:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "1. 在开发机监控 MQTT:"
echo "   mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/#' -v"
echo ""
echo "2. 实时查看设备日志:"
echo "   ssh root@$DEVICE_IP journalctl -u xboard -f | grep xlinks"
echo ""
echo "3. 如果仍无消息，检查:"
echo "   - xlinks 是否连接成功（查看日志）"
echo "   - 是否有数据采集（是否配置了设备和测点）"
echo "   - 推送间隔是否太长（建议设置为10秒测试）"
echo ""
echo "备份文件位置: ${DB_PATH}.bak.* (如需回滚)"
echo ""

