#!/bin/bash
# 检查为什么有多个 xlinks 实例

echo "╔══════════════════════════════════════════════════════════════╗"
echo "║           检查 xlinks 多实例问题                              ║"
echo "╚══════════════════════════════════════════════════════════════╝"
echo ""

DEVICE_IP="${1:-192.168.2.214}"

echo "设备: $DEVICE_IP"
echo ""

echo "=== 1. 检查数据库中的 xlinks 配置记录 ==="
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
ssh root@$DEVICE_IP "sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db" <<'EOF'
.mode column
.headers on
.width 18 15 10 25 8
SELECT 
    substr(id, 1, 18) as config_id,
    json_extract(option, '$.name') as name,
    json_extract(option, '$.protocol') as protocol,
    json_extract(option, '$.guid') as guid,
    json_extract(option, '$.enable') as enabled
FROM north 
WHERE json_extract(option, '$.protocol') = 'xlinks'
ORDER BY id;
EOF

echo ""
echo "=== 2. 统计 xlinks 配置数量 ==="
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
COUNT=$(ssh root@$DEVICE_IP "sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db \"SELECT COUNT(*) FROM north WHERE json_extract(option, '\\\$.protocol') = 'xlinks';\"")
echo "配置记录数量: $COUNT"

if [ "$COUNT" -gt 1 ]; then
    echo "⚠️  发现多个配置记录！"
else
    echo "✅ 只有 1 个配置记录"
fi

echo ""
echo "=== 3. 检查日志中的客户端实例 ==="
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "最近 50 行日志中的客户端 ID:"
ssh root@$DEVICE_IP "journalctl -u xboard -n 50 --no-pager | grep -oE 'id:[a-f0-9]{32}|id:$' | sort | uniq -c"

echo ""
echo "=== 4. 分析原因 ==="
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

if [ "$COUNT" -gt 1 ]; then
    echo "原因: 数据库中有 $COUNT 条 xlinks 配置"
    echo ""
    echo "可能的情况:"
    echo "  1. 通过 Web 界面创建了多次"
    echo "  2. 测试时创建了多个但没删除"
    echo "  3. 插件更新/重装时没清理旧配置"
    echo ""
    echo "解决方案:"
    echo "  1. 查看上面的配置详情，确定要保留哪个"
    echo "  2. 删除不需要的配置（保留其中一个）"
    echo ""
    echo "删除命令示例:"
    echo "  ssh root@$DEVICE_IP"
    echo "  # 删除指定 ID 的配置"
    echo "  sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db \\"
    echo "    \"DELETE FROM north WHERE id = '要删除的完整ID';\""
    echo "  # 重启 xboard"
    echo "  systemctl restart xboard"
elif [ "$COUNT" -eq 1 ]; then
    echo "数据库中只有 1 条配置，但日志显示多个客户端实例"
    echo ""
    echo "可能的原因:"
    echo "  1. 代码中某处重复创建了客户端"
    echo "  2. UpdateOption 时创建了新客户端但没删除旧的"
    echo "  3. 配置更新触发了多次客户端创建"
    echo ""
    echo "需要检查代码:"
    echo "  - xlinks_center.cpp 的 UpdateOption()"
    echo "  - xlinks_client_mgr.cpp 的 AddClient()"
    echo "  - 是否在配置更新时创建了新客户端但没删除旧的"
else
    echo "✅ 没有 xlinks 配置，这不对..."
fi

echo ""
echo "=== 5. 快速修复建议 ==="
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

if [ "$COUNT" -gt 1 ]; then
    echo "方案 1: 保留最新的，删除旧的"
    echo "────────────────────────────────────────────────────────────"
    echo "ssh root@$DEVICE_IP <<'REMOTE'"
    echo "# 列出所有配置"
    echo "sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db \\"
    echo "  \"SELECT id, json_extract(option, '\\\$.name') FROM north WHERE json_extract(option, '\\\$.protocol') = 'xlinks';\""
    echo ""
    echo "# 删除不需要的（替换为实际ID）"
    echo "# sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db \\"
    echo "#   \"DELETE FROM north WHERE id = '不需要的ID';\""
    echo ""
    echo "# 重启"
    echo "systemctl restart xboard"
    echo "REMOTE"
    echo ""
    echo "方案 2: 全部删除，重新创建"
    echo "────────────────────────────────────────────────────────────"
    echo "ssh root@$DEVICE_IP <<'REMOTE'"
    echo "# 删除所有 xlinks 配置"
    echo "sqlite3 /opt/xbrother/xboard.v2/config/data/xboard.db \\"
    echo "  \"DELETE FROM north WHERE json_extract(option, '\\\$.protocol') = 'xlinks';\""
    echo ""
    echo "# 重启"
    echo "systemctl restart xboard"
    echo "REMOTE"
    echo ""
    echo "然后通过 Web 界面重新创建 xlinks 实例"
fi

echo ""

