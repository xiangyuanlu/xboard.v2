#!/bin/bash
# 验证 xlinks 插件部署是否成功

DEVICE_IP="192.168.2.214"
DEV_MQTT="192.168.33.240:1883"

echo "╔══════════════════════════════════════════════════════════════╗"
echo "║              验证 xlinks 插件部署                             ║"
echo "╚══════════════════════════════════════════════════════════════╝"
echo ""

echo "📦 本地最新插件信息:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
LOCAL_TAR="/home/xbrother/project-new/au02/xboard.v2/dist/package/xlinks/xlinks_1.0.0.tar"
LOCAL_SO="/home/xbrother/project-new/au02/xboard.v2/dist/package/xlinks/libxlinks_northor.so"

if [ -f "$LOCAL_TAR" ]; then
    echo "文件: $LOCAL_TAR"
    ls -lh "$LOCAL_TAR"
    echo ""
    echo "MD5:"
    md5sum "$LOCAL_TAR"
    echo ""
    echo "包内 .so 的 MD5:"
    tar -xf "$LOCAL_TAR" armv5/libxlinks_northor.so -O | md5sum
    echo ""
    echo "最新编译 .so 的 MD5:"
    md5sum "$LOCAL_SO"
else
    echo "❌ 找不到插件文件"
    exit 1
fi

echo ""
echo "🔍 检查源代码修改:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "查找 Init() 函数的关键修改..."
if grep -A 3 "如果已经初始化，直接返回成功" /home/xbrother/project-new/au02/xboard.v2/north/xlinks/xlinks_client.cpp > /dev/null; then
    echo "✅ 源代码已包含修复（幂等性检查）"
else
    echo "❌ 源代码未修改或修改丢失"
fi

echo ""
echo "📤 上传插件到设备:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "scp $LOCAL_TAR root@$DEVICE_IP:/tmp/"
echo ""
read -p "是否现在上传? (y/N): " UPLOAD

if [ "$UPLOAD" = "y" ] || [ "$UPLOAD" = "Y" ]; then
    scp "$LOCAL_TAR" root@$DEVICE_IP:/tmp/
    if [ $? -eq 0 ]; then
        echo "✅ 上传成功"
    else
        echo "❌ 上传失败"
        exit 1
    fi
else
    echo "⏭️  跳过上传"
fi

echo ""
echo "🔧 部署步骤:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "1. 访问 Web 界面: http://$DEVICE_IP:端口/"
echo "2. 进入: 工程配置 → 北向连接 → 插件管理"
echo "3. 删除旧的 xlinks 插件"
echo "4. 导入新插件: /tmp/xlinks_1.0.0.tar"
echo "5. 创建实例，配置:"
echo "   - 服务器地址: $DEV_MQTT"
echo "   - 设备序列号: AU02-001"
echo "6. 保存并启用"
echo ""

echo "✅ 验证部署成功的标志:"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo ""
echo "在设备上查看日志:"
echo "  ssh root@$DEVICE_IP"
echo "  journalctl -u xboard -f | grep xlinks"
echo ""
echo "预期看到:"
echo "  ✅ [I] Starting client"
echo "  ✅ [I] Connecting to $DEV_MQTT"
echo "  ✅ [I] Connected"
echo ""
echo "不应该看到:"
echo "  ❌ [E] Init failed"
echo ""
echo "在开发机监控 MQTT:"
echo "  mosquitto_sub -h localhost -p 1883 -t '/xlinks-iot/#' -v"
echo ""
echo "预期收到消息:"
echo "  ✅ /xlinks-iot/AU02-001/online {...}"
echo "  ✅ /xlinks-iot/AU02-001/properties/report {...}"
echo ""
echo "检查连接:"
echo "  sudo netstat -antp | grep 1883 | grep $DEVICE_IP"
echo ""
echo "预期看到:"
echo "  ✅ tcp ... $DEV_MQTT ... $DEVICE_IP:xxxxx ESTABLISHED"
echo ""

