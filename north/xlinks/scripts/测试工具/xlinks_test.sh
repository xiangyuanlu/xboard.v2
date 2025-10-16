#!/bin/bash
# Xlinks MQTT 测试工具 - 集成版
# 功能：认证测试、消息监听、发布订阅

set -e

# =============================================================================
# 颜色定义
# =============================================================================

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
MAGENTA='\033[0;35m'
NC='\033[0m' # No Color

# =============================================================================
# 默认配置
# =============================================================================

# MQTT Broker 配置
MQTT_HOST="${MQTT_HOST:-127.0.0.1}"
MQTT_PORT="${MQTT_PORT:-1883}"

# Xlinks 配置
PRODUCT_ID="${PRODUCT_ID:-jetlinks_gateway}"
DEVICE_ID="${DEVICE_ID:-gateway001}"

# 认证配置
SECURE_ID=""
SECURE_KEY=""
USERNAME=""
PASSWORD=""
NO_AUTH="false"

# 订阅配置
SUBSCRIBE_MODE="1"  # 1:所有消息 2:产品消息 3:网关消息 4:关键消息

# =============================================================================
# 打印函数
# =============================================================================

print_header() {
    echo -e "${GREEN}╔══════════════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${GREEN}║                                                                       ║${NC}"
    echo -e "${GREEN}║        🔐 Xlinks MQTT 测试工具 (集成版)                             ║${NC}"
    echo -e "${GREEN}║                                                                       ║${NC}"
    echo -e "${GREEN}╚══════════════════════════════════════════════════════════════════════╝${NC}"
    echo ""
}

print_section() {
    echo -e "${BLUE}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    echo -e "${BLUE}$1${NC}"
    echo -e "${BLUE}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
}

print_success() {
    echo -e "${GREEN}✅ $1${NC}"
}

print_error() {
    echo -e "${RED}❌ $1${NC}"
}

print_warning() {
    echo -e "${YELLOW}⚠️  $1${NC}"
}

print_info() {
    echo -e "${CYAN}ℹ️  $1${NC}"
}

# =============================================================================
# 帮助信息
# =============================================================================

show_usage() {
    cat << 'EOF'
╔══════════════════════════════════════════════════════════════════════╗
║                                                                       ║
║        🔐 Xlinks MQTT 测试工具                                      ║
║                                                                       ║
╚══════════════════════════════════════════════════════════════════════╝

使用方法:
  ./xlinks_test.sh <命令> [选项]

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
📋 命令列表
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

  gen-auth      生成认证凭证
  test-conn     测试 MQTT 连接
  subscribe     订阅 MQTT 消息（支持多种模式）
  publish       发布 MQTT 消息
  monitor       实时监听消息（带格式化）
  help          显示此帮助信息

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
🔧 通用选项
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

连接配置:
  --host <IP>           MQTT Broker 地址 (默认: 127.0.0.1)
  --port <PORT>         MQTT Broker 端口 (默认: 1883)

设备配置:
  --product-id <ID>     产品ID (默认: jetlinks_gateway)
  --device-id <ID>      设备ID (默认: gateway001)

Xlinks 认证:
  --secure-id <ID>      安全ID
  --secure-key <KEY>    安全密钥

简单认证:
  --username <USER>     MQTT 用户名
  --password <PASS>     MQTT 密码

其他:
  --no-auth             不使用认证
  --topic <TOPIC>       MQTT Topic
  --message <MSG>       消息内容
  --mode <1-4>          订阅模式 (1:所有 2:产品 3:网关 4:关键)

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
📖 使用示例
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

1. 生成认证凭证:
   ./xlinks_test.sh gen-auth \
       --secure-id jetlinks \
       --secure-key test_secret_key

2. 测试连接（Xlinks 认证）:
   ./xlinks_test.sh test-conn \
       --host 192.168.1.100 \
       --secure-id jetlinks \
       --secure-key test_secret_key

3. 订阅所有消息（无认证）:
   ./xlinks_test.sh subscribe --mode 1 --no-auth

4. 订阅产品消息:
   ./xlinks_test.sh subscribe \
       --mode 2 \
       --product-id jetlinks_gateway \
       --no-auth

5. 订阅网关消息（带认证）:
   ./xlinks_test.sh subscribe \
       --mode 3 \
       --device-id gw001 \
       --secure-id jetlinks \
       --secure-key test_key

6. 实时监听并格式化:
   ./xlinks_test.sh monitor \
       --mode 4 \
       --device-id gw001 \
       --no-auth

7. 发布测试消息:
   ./xlinks_test.sh publish \
       --topic "/test/topic" \
       --message '{"test":"data"}' \
       --no-auth

8. 发布消息（简单认证）:
   ./xlinks_test.sh publish \
       --topic "/jetlinks_gateway/gw001/properties/report" \
       --message '{"properties":{"temp":25}}' \
       --username admin \
       --password 123456

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
📝 订阅模式说明
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

模式 1 - 所有消息:
  订阅: #
  说明: 监听所有 MQTT 消息（慎用，消息量大）

模式 2 - 产品消息:
  订阅: /<productId>/#
  说明: 监听指定产品的所有消息

模式 3 - 网关消息:
  订阅: /<productId>/<deviceId>/#
  说明: 监听指定网关的所有消息（含子设备）

模式 4 - 关键消息:
  订阅: 网关和子设备的关键 Topic
  - /<productId>/<deviceId>/online
  - /<productId>/<deviceId>/offline
  - /<productId>/<deviceId>/properties/report
  - /<productId>/<deviceId>/child/+/properties/report
  - /<productId>/<deviceId>/event/#

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
🔧 依赖工具
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

必需:
  mosquitto-clients  (mosquitto_pub, mosquitto_sub)

可选:
  jq                 (JSON 格式化)

安装命令:
  Ubuntu/Debian: sudo apt-get install mosquitto-clients jq
  CentOS/RHEL:   sudo yum install mosquitto jq

EOF
}

# =============================================================================
# 工具函数
# =============================================================================

# 检查 mosquitto 客户端
check_mosquitto() {
    if ! command -v mosquitto_sub &> /dev/null || ! command -v mosquitto_pub &> /dev/null; then
        print_error "未找到 mosquitto-clients"
        echo ""
        echo "请安装:"
        echo "  Ubuntu/Debian: sudo apt-get install mosquitto-clients"
        echo "  CentOS/RHEL:   sudo yum install mosquitto"
        exit 1
    fi
}

# 获取毫秒级时间戳
get_timestamp_ms() {
    date +%s%3N
}

# 生成 MD5 哈希
generate_md5() {
    echo -n "$1" | md5sum | awk '{print $1}'
}

# 生成 Xlinks 认证凭证
generate_xlinks_auth() {
    local secure_id="$1"
    local secure_key="$2"
    local timestamp=$(get_timestamp_ms)
    
    # 拼接字符串: secureId|timestamp|secureKey
    local to_hash="${secure_id}|${timestamp}|${secure_key}"
    
    # 计算 MD5
    local password=$(generate_md5 "$to_hash")
    
    # 用户名: secureId|timestamp
    local username="${secure_id}|${timestamp}"
    
    echo "$username|$password"
}

# 构建认证参数
build_auth_args() {
    local auth_args=""
    
    if [ "$NO_AUTH" = "true" ]; then
        echo ""
        return
    fi
    
    if [ -n "$SECURE_ID" ] && [ -n "$SECURE_KEY" ]; then
        # Xlinks 标准认证
        local auth=$(generate_xlinks_auth "$SECURE_ID" "$SECURE_KEY")
        local username=$(echo "$auth" | cut -d'|' -f1,2)
        local password=$(echo "$auth" | cut -d'|' -f3)
        echo "-u '$username' -P '$password'"
    elif [ -n "$USERNAME" ] && [ -n "$PASSWORD" ]; then
        # 简单认证
        echo "-u '$USERNAME' -P '$PASSWORD'"
    else
        echo ""
    fi
}

# 格式化消息
format_message() {
    local line="$1"
    local timestamp=$(date '+%Y-%m-%d %H:%M:%S')
    
    # 提取 Topic 和消息内容
    local topic=$(echo "$line" | awk '{print $1}')
    local message=$(echo "$line" | cut -d' ' -f2-)
    
    # 根据 Topic 类型添加颜色
    local color=$NC
    local icon="📨"
    
    if [[ "$topic" == *"/online" ]]; then
        color=$GREEN
        icon="🟢"
    elif [[ "$topic" == *"/offline" ]]; then
        color=$RED
        icon="🔴"
    elif [[ "$topic" == *"/properties/report" ]]; then
        color=$BLUE
        icon="📊"
    elif [[ "$topic" == *"/event/"* ]]; then
        color=$YELLOW
        icon="⚡"
    elif [[ "$topic" == *"/properties/read" ]] || [[ "$topic" == *"/properties/write" ]]; then
        color=$MAGENTA
        icon="📝"
    fi
    
    echo -e "${color}${icon} [${timestamp}] ${topic}${NC}"
    
    # 尝试格式化 JSON
    if command -v jq &> /dev/null && [ -n "$message" ]; then
        echo "$message" | jq '.' 2>/dev/null || echo "$message"
    else
        echo "$message"
    fi
    echo ""
}

# =============================================================================
# 命令实现
# =============================================================================

# 命令：生成认证凭证
cmd_gen_auth() {
    print_section "🔐 生成 Xlinks 认证凭证"
    echo ""
    
    if [ -z "$SECURE_ID" ] || [ -z "$SECURE_KEY" ]; then
        print_error "缺少必要参数: --secure-id 和 --secure-key"
        echo ""
        echo "使用示例:"
        echo "  $0 gen-auth --secure-id jetlinks --secure-key test_secret_key"
        exit 1
    fi
    
    local timestamp=$(get_timestamp_ms)
    local to_hash="${SECURE_ID}|${timestamp}|${SECURE_KEY}"
    local password=$(generate_md5 "$to_hash")
    local username="${SECURE_ID}|${timestamp}"
    
    echo "配置参数:"
    echo "  secureId:  ${SECURE_ID}"
    echo "  secureKey: ${SECURE_KEY}"
    echo ""
    echo "时间信息:"
    echo "  当前时间:  $(date)"
    echo "  时间戳(ms): ${timestamp}"
    echo ""
    echo "生成的认证凭证:"
    echo "  用户名: ${username}"
    echo "  密码:   ${password}"
    echo ""
    echo "原始字符串:"
    echo "  ${to_hash}"
    echo ""
    print_success "认证凭证生成完成！"
    echo ""
    echo "💡 使用方法:"
    echo "   在 xweb 配置界面填入:"
    echo "   - 认证方式: Xlinks标准认证"
    echo "   - 安全ID:   ${SECURE_ID}"
    echo "   - 安全密钥: ${SECURE_KEY}"
    echo ""
}

# 命令：测试连接
cmd_test_conn() {
    print_section "🧪 测试 MQTT 连接"
    echo ""
    
    check_mosquitto
    
    echo "连接参数:"
    echo "  Broker: ${MQTT_HOST}:${MQTT_PORT}"
    
    if [ "$NO_AUTH" = "true" ]; then
        echo "  认证:   无认证"
    elif [ -n "$SECURE_ID" ] && [ -n "$SECURE_KEY" ]; then
        echo "  认证:   Xlinks标准认证"
        echo "  secureId: ${SECURE_ID}"
        local auth=$(generate_xlinks_auth "$SECURE_ID" "$SECURE_KEY")
        local username=$(echo "$auth" | cut -d'|' -f1,2)
        echo "  用户名: ${username}"
    elif [ -n "$USERNAME" ]; then
        echo "  认证:   简单用户名密码"
        echo "  用户名: ${USERNAME}"
    fi
    
    echo ""
    echo "正在测试连接..."
    
    local auth_args=$(build_auth_args)
    local test_topic="/test/connection/$(date +%s)"
    local test_msg="Connection test at $(date)"
    
    if eval "timeout 5 mosquitto_pub -h '$MQTT_HOST' -p '$MQTT_PORT' $auth_args -t '$test_topic' -m '$test_msg' -d" 2>&1 | grep -qi "error\|refused\|failed"; then
        print_error "连接失败！"
        echo ""
        echo "请检查:"
        echo "  1. Broker 地址和端口是否正确"
        echo "  2. 认证参数是否正确"
        echo "  3. Broker 是否正在运行"
        echo "  4. 防火墙是否允许连接"
        exit 1
    else
        print_success "连接测试成功！"
        echo ""
        echo "测试消息已发送到: ${test_topic}"
    fi
    echo ""
}

# 命令：订阅消息
cmd_subscribe() {
    print_section "📥 订阅 MQTT 消息"
    echo ""
    
    check_mosquitto
    
    if [ -n "$TOPIC" ]; then
        # 直接订阅指定 Topic
        local topics=("$TOPIC")
        local desc="指定 Topic: $TOPIC"
    else
        # 根据模式订阅
        case $SUBSCRIBE_MODE in
            1)
                local topics=("#")
                local desc="所有 MQTT 消息"
                ;;
            2)
                local topics=("/${PRODUCT_ID}/#")
                local desc="产品 ${PRODUCT_ID} 的所有消息"
                ;;
            3)
                local topics=("/${PRODUCT_ID}/${DEVICE_ID}/#")
                local desc="网关 ${DEVICE_ID} 的所有消息（包括子设备）"
                ;;
            4)
                local topics=(
                    "/${PRODUCT_ID}/${DEVICE_ID}/online"
                    "/${PRODUCT_ID}/${DEVICE_ID}/offline"
                    "/${PRODUCT_ID}/${DEVICE_ID}/properties/report"
                    "/${PRODUCT_ID}/${DEVICE_ID}/child/+/properties/report"
                    "/${PRODUCT_ID}/${DEVICE_ID}/event/#"
                )
                local desc="网关和子设备的关键消息"
                ;;
            *)
                print_error "无效的订阅模式: ${SUBSCRIBE_MODE}"
                exit 1
                ;;
        esac
    fi
    
    echo "订阅配置:"
    echo "  Broker: ${MQTT_HOST}:${MQTT_PORT}"
    echo "  模式:   ${desc}"
    
    if [ "$NO_AUTH" = "true" ]; then
        echo "  认证:   无认证"
    elif [ -n "$SECURE_ID" ] && [ -n "$SECURE_KEY" ]; then
        echo "  认证:   Xlinks标准认证"
    elif [ -n "$USERNAME" ]; then
        echo "  认证:   简单用户名密码"
    fi
    
    echo ""
    echo "订阅 Topic:"
    for t in "${topics[@]}"; do
        echo "  • $t"
    done
    
    echo ""
    print_info "开始监听... (Ctrl+C 停止)"
    echo ""
    
    local auth_args=$(build_auth_args)
    local topic_args=""
    for t in "${topics[@]}"; do
        topic_args="$topic_args -t '$t'"
    done
    
    eval "mosquitto_sub -h '$MQTT_HOST' -p '$MQTT_PORT' $auth_args $topic_args -v"
}

# 命令：实时监听（带格式化）
cmd_monitor() {
    print_section "🔍 实时监听 MQTT 消息"
    echo ""
    
    check_mosquitto
    
    if [ -n "$TOPIC" ]; then
        local topics=("$TOPIC")
        local desc="指定 Topic: $TOPIC"
    else
        case $SUBSCRIBE_MODE in
            1)
                local topics=("#")
                local desc="所有 MQTT 消息"
                ;;
            2)
                local topics=("/${PRODUCT_ID}/#")
                local desc="产品 ${PRODUCT_ID} 的所有消息"
                ;;
            3)
                local topics=("/${PRODUCT_ID}/${DEVICE_ID}/#")
                local desc="网关 ${DEVICE_ID} 的所有消息"
                ;;
            4)
                local topics=(
                    "/${PRODUCT_ID}/${DEVICE_ID}/online"
                    "/${PRODUCT_ID}/${DEVICE_ID}/offline"
                    "/${PRODUCT_ID}/${DEVICE_ID}/properties/report"
                    "/${PRODUCT_ID}/${DEVICE_ID}/child/+/properties/report"
                    "/${PRODUCT_ID}/${DEVICE_ID}/event/#"
                )
                local desc="网关和子设备的关键消息"
                ;;
            *)
                print_error "无效的订阅模式: ${SUBSCRIBE_MODE}"
                exit 1
                ;;
        esac
    fi
    
    echo "监听配置:"
    echo "  Broker: ${MQTT_HOST}:${MQTT_PORT}"
    echo "  模式:   ${desc}"
    echo ""
    print_info "开始监听... (Ctrl+C 停止)"
    echo ""
    echo -e "${BLUE}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    
    local auth_args=$(build_auth_args)
    local topic_args=""
    for t in "${topics[@]}"; do
        topic_args="$topic_args -t '$t'"
    done
    
    eval "mosquitto_sub -h '$MQTT_HOST' -p '$MQTT_PORT' $auth_args $topic_args -v" | while read -r line; do
        format_message "$line"
    done
}

# 命令：发布消息
cmd_publish() {
    print_section "📤 发布 MQTT 消息"
    echo ""
    
    if [ -z "$TOPIC" ] || [ -z "$MESSAGE" ]; then
        print_error "缺少必要参数: --topic 和 --message"
        exit 1
    fi
    
    check_mosquitto
    
    echo "发布参数:"
    echo "  Broker: ${MQTT_HOST}:${MQTT_PORT}"
    echo "  Topic:  ${TOPIC}"
    echo "  消息:   ${MESSAGE}"
    
    if [ "$NO_AUTH" = "true" ]; then
        echo "  认证:   无认证"
    elif [ -n "$SECURE_ID" ] && [ -n "$SECURE_KEY" ]; then
        echo "  认证:   Xlinks标准认证"
    elif [ -n "$USERNAME" ]; then
        echo "  认证:   简单用户名密码"
    fi
    
    echo ""
    echo "正在发布消息..."
    
    local auth_args=$(build_auth_args)
    
    if eval "mosquitto_pub -h '$MQTT_HOST' -p '$MQTT_PORT' $auth_args -t '$TOPIC' -m '$MESSAGE' -d"; then
        print_success "消息发布成功！"
    else
        print_error "消息发布失败！"
        exit 1
    fi
    echo ""
}

# =============================================================================
# 参数解析
# =============================================================================

COMMAND=""
TOPIC=""
MESSAGE=""

if [ $# -eq 0 ]; then
    print_header
    show_usage
    exit 0
fi

COMMAND=$1
shift

while [[ $# -gt 0 ]]; do
    case $1 in
        --host)
            MQTT_HOST="$2"
            shift 2
            ;;
        --port)
            MQTT_PORT="$2"
            shift 2
            ;;
        --product-id)
            PRODUCT_ID="$2"
            shift 2
            ;;
        --device-id)
            DEVICE_ID="$2"
            shift 2
            ;;
        --secure-id)
            SECURE_ID="$2"
            shift 2
            ;;
        --secure-key)
            SECURE_KEY="$2"
            shift 2
            ;;
        --username)
            USERNAME="$2"
            shift 2
            ;;
        --password)
            PASSWORD="$2"
            shift 2
            ;;
        --no-auth)
            NO_AUTH="true"
            shift
            ;;
        --topic)
            TOPIC="$2"
            shift 2
            ;;
        --message)
            MESSAGE="$2"
            shift 2
            ;;
        --mode)
            SUBSCRIBE_MODE="$2"
            shift 2
            ;;
        *)
            print_error "未知选项: $1"
            echo ""
            show_usage
            exit 1
            ;;
    esac
done

# =============================================================================
# 主程序
# =============================================================================

print_header

case $COMMAND in
    gen-auth)
        cmd_gen_auth
        ;;
    test-conn)
        cmd_test_conn
        ;;
    subscribe)
        cmd_subscribe
        ;;
    monitor)
        cmd_monitor
        ;;
    publish)
        cmd_publish
        ;;
    help|--help|-h)
        show_usage
        ;;
    *)
        print_error "未知命令: $COMMAND"
        echo ""
        show_usage
        exit 1
        ;;
esac

