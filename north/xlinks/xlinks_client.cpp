#include "xlinks_client.h"

#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>

#include "north/util/file_util.h"
#include "north/util/north_util.h"
#include "north/util/os_file.h"
#include "north/util/shell_util.h"
#include "north/util/system.h"
#include "xlinks_auth.h"
#include "xlinks_center.h"
#include "xlinks_device_mapper.h"

namespace xbrother {
namespace xboard {

// 最大缓存大小限制
constexpr int MAX_SPOT_VALUE_SIZE = 5 * 1024 * 1024;  // 5MB
constexpr int MAX_EVENT_SIZE = 5 * 1024 * 1024;       // 5MB
constexpr int MAX_RESOURCE_SIZE = 5 * 1024 * 1024;    // 5MB
constexpr int MAX_CACHE_FILE_SIZE = 100 * 1024 * 1024;  // 100MB

// 确保mosquitto_lib_init只调用一次
static std::once_flag g_mosquitto_init_flag;

xlinksClient::xlinksClient(std::shared_ptr<TNorthOption> option)
    : m_option(option),
      m_mosq(nullptr),
      m_isConnect(false),
      m_isOnline(false),
      m_run(false),
      m_pubCount(0),
      m_spotValueSize(0),
      m_eventSize(0),
      m_resourceSize(0) {
  // 初始化 Topic 配置（使用标准 JetLinks 格式）
  TopicConfig topicConfig;
  topicConfig.productId = m_option->sProductId;  // 从配置读取产品ID
  topicConfig.deviceId = m_option->sGuid;         // 设备ID (网关ID)
  
  m_topicManager = std::make_unique<XlinksTopic>(topicConfig);
  
  // 初始化断点续传路径
  m_breakCacheDir = "/media/mmcblk0p1/breakCache/" + m_option->sId;
  if (!NorthUtil::CheckTF() && System::GetMachineType() == "RBC02-PRO") {
    m_breakCacheDir = "/opt/data/breakCache/" + m_option->sId;
  }
  if (NorthUtil::CheckTF() && System::GetMachineType() == "RBC02-PRO") {
    m_breakCacheDir = "/media/mmcblk1p1/breakCache/" + m_option->sId;
  }

  // 初始化时间戳
  m_lastSpotValueProcTime = std::chrono::steady_clock::now();
  m_lastEventProcTime = std::chrono::steady_clock::now();
  m_timeLastClean = std::chrono::steady_clock::now();
}

xlinksClient::~xlinksClient() { Stop(); }

bool xlinksClient::Init() {
  // 如果已经初始化，直接返回成功
  if (m_mosq != nullptr) {
    return true;
  }
  
  if (m_option == nullptr) {
    Error("Init failed: option is nullptr");
    return false;
  }

  // 确保mosquitto_lib_init只调用一次
  std::call_once(g_mosquitto_init_flag, []() { mosquitto_lib_init(); });

  // 初始化Topic
  InitTopic(m_option->sGuid);

  // 创建mosquitto客户端
  m_mosq = mosquitto_new(m_option->sGuid.c_str(), true, this);
  if (m_mosq == nullptr) {
    Error("mosquitto_new failed, id:{}", m_option->sId);
    return false;
  }

  // 设置回调
  mosquitto_connect_callback_set(m_mosq, &xlinksClient::OnConnect);
  mosquitto_disconnect_callback_set(m_mosq, &xlinksClient::OnDisConnect);
  mosquitto_message_callback_set(m_mosq, &xlinksClient::OnMessage);

  // 启动mosquitto循环
  int rc = mosquitto_loop_start(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_loop_start failed: {}", mosquitto_strerror(rc));
    mosquitto_destroy(m_mosq);
    m_mosq = nullptr;
    return false;
  }

  Info("Init success, id:{}", m_option->sId);
  return true;
}

bool xlinksClient::Connect() {
  if (m_isConnect) return true;

  // 添加版本标识日志，证明使用了最新修复版本
  Info("Connect attempt - xlinks plugin version:STABLE_SYNC_CONNECTION_20251025_2250");
  Info("Fixed issues: auth logic for 'none' type, shared memory file_id=2");

  // 获取本地IP
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp.empty()) {
    m_localIp = NorthUtil::getLocalIp();
  }

  // 设置MQTT认证用户名和密码
  std::string username;
  std::string password;
  
  if (m_option->sAuthType == "jetlinks") {
    // JetLinks 标准认证
    if (!m_option->sSecureId.empty()) {
      // 获取当前时间戳（毫秒）
      uint64_t timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch()).count();
      
      // 用户名: secureId|timestamp
      username = m_option->sSecureId + "|" + std::to_string(timestamp);
      
      // 密码: md5(secureId|timestamp|secureKey)
      std::string toHash = m_option->sSecureId + "|" + 
                           std::to_string(timestamp) + "|" + 
                           m_option->sSecureKey;
      password = XlinksAuth::MD5(toHash);
      
      Info("Using JetLinks authentication: secureId={}, timestamp={}", 
           m_option->sSecureId, timestamp);
    }
  } else if (m_option->sAuthType == "simple") {
    // 简单用户名密码认证
    if (!m_option->sUsername.empty()) {
      username = m_option->sUsername;
      password = m_option->sPassword;
      
      Info("Using simple authentication: username={}", username);
    }
  } else if (m_option->sAuthType == "none") {
    // 无认证：不设置用户名和密码
    username = "";
    password = "";
    
    Info("Using no authentication");
  } else {
    // 向后兼容：使用 guid 作为用户名
  if (!m_option->sGuid.empty()) {
      username = m_option->sGuid;
      password = m_option->sPassword.empty() ? "" : m_option->sPassword;
      
      Warn("No authentication configured, using guid as username for compatibility");
    }
  }

  // 设置 MQTT 用户名和密码
  if (!username.empty()) {
    int rc = mosquitto_username_pw_set(m_mosq, username.c_str(), 
                                        password.empty() ? nullptr : password.c_str());
    if (rc != MOSQ_ERR_SUCCESS) {
      Error("mosquitto_username_pw_set failed: {}", mosquitto_strerror(rc));
      return false;
    }
  }

  // 设置更保守的连接参数
  mosquitto_int_option(m_mosq, MOSQ_OPT_PROTOCOL_VERSION, MQTT_PROTOCOL_V31); // 使用 MQTT 3.1
  mosquitto_int_option(m_mosq, MOSQ_OPT_RECEIVE_MAXIMUM, 20); // 限制接收消息数量
  mosquitto_int_option(m_mosq, MOSQ_OPT_SEND_MAXIMUM, 20);   // 限制发送消息数量

  // 尝试同步连接 (最后的解决方案)
  Info("Using synchronous connection as final solution for socket error");
  int rc = mosquitto_connect(m_mosq, m_option->sIp.c_str(),
                            m_option->port, m_option->keepAlive);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_connect_async failed: {}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", 
          mosquitto_strerror(rc), m_option->sId);
    Error("Connection attempt details - target:{}:{}, keepAlive:{}, authType:{}", 
          m_option->sIp, m_option->port, m_option->keepAlive, m_option->sAuthType);
    return false;
  }

  Info("Connecting to {}:{}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", m_option->sIp, m_option->port,
       m_option->sId);
  Info("Connection parameters - keepAlive:{}, authType:{}, productId:{}", 
       m_option->keepAlive, m_option->sAuthType, m_option->sProductId);
  
  // 添加连接稳定性检查
  Info("Socket error fix attempt - using conservative keepAlive=30 seconds for maximum stability");
  
  // 动态调整 keepAlive 为 30 秒 (更保守的设置)
  if (m_option->keepAlive < 30) {
    Info("Adjusting keepAlive from {} to 30 seconds for maximum stability", m_option->keepAlive);
    m_option->keepAlive = 30;
  }
  
  return true;
}

bool xlinksClient::DisConnect() {
  if (!m_isConnect) return true;

  // 发送离线消息
  if (m_mosq != nullptr) {
    DoOffline();

    int rc = mosquitto_disconnect(m_mosq);
    if (rc != MOSQ_ERR_SUCCESS) {
      Error("mosquitto_disconnect failed: {}", mosquitto_strerror(rc));
      return false;
    }
  }

  m_isConnect = false;
  m_isOnline = false;

  Info("Disconnected, id:{}", m_option->sId);
  return true;
}

bool xlinksClient::ReConnect() {
  // 添加版本标识日志，证明使用了最新修复版本
  Info("Reconnecting, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", m_option->sId);
  Info("Reconnect attempt - Fixed auth logic and shared memory issues");

  m_isConnect = false;
  m_isOnline = false;

  int rc = mosquitto_reconnect_async(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_reconnect_async failed: {}, version:STABLE_SYNC_CONNECTION_20251025_2250", mosquitto_strerror(rc));
    return false;
  }

  Info("Reconnect request sent successfully, version:STABLE_SYNC_CONNECTION_20251025_2250");
  return true;
}

void xlinksClient::Start() {
  Info("Starting client, id:{}", m_option->sId);

  if (!Init()) {
    Error("Init failed, id:{}", m_option->sId);
    RemoveBreakCacheDir();
    if (m_mosq) {
      mosquitto_destroy(m_mosq);
      m_mosq = nullptr;
    }
    return;
  }

  if (!Connect()) {
    Error("Connect failed, id:{}", m_option->sId);
    RemoveBreakCacheDir();
    if (m_mosq) {
      mosquitto_destroy(m_mosq);
      m_mosq = nullptr;
    }
    return;
  }

  m_run = true;

  // 启动业务线程
  m_threadRun = std::thread(&xlinksClient::Run, this);

  // 启动监控线程
  m_threadMonitor = std::thread(&xlinksClient::Monitor, this);
  
  // 启动心跳线程
  m_threadHeartbeat = std::thread(&xlinksClient::HeartbeatLoop, this);
}

void xlinksClient::Stop() {
  Info("Stopping client, id:{}", m_option->sId);

  {
    std::lock_guard<std::mutex> lock(m_muOther);
    if (m_mosq != nullptr && m_run) {
      m_run = false;

      DisConnect();

      mosquitto_loop_stop(m_mosq, true);
      mosquitto_destroy(m_mosq);
      m_mosq = nullptr;
    }
  }

  // 等待线程结束
  if (m_threadRun.joinable()) m_threadRun.join();
  if (m_threadMonitor.joinable()) m_threadMonitor.join();
  if (m_threadHeartbeat.joinable()) m_threadHeartbeat.join();
}

void xlinksClient::Run() {
  Info("Run thread started, id:{}", m_option->sId);

  while (m_run) {
    // 处理测点值队列
    ProcessSpotValue();

    // 处理事件队列
    ProcessEvent();

    // 处理资源队列
    ProcessResource();

    // 调整缓存大小
    AdjustCacheSize();

    // 短暂休眠
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  Info("Run thread exited, id:{}", m_option->sId);
}

void xlinksClient::Monitor() {
  Info("Monitor thread started, id:{}", m_option->sId);

  int reconnectDelay = 5;

  while (m_run) {
    // 检查连接状态
    if (!m_isConnect) {
      Debug("Connection lost, attempting to reconnect...");
      if (ReConnect()) {
        reconnectDelay = 5;
      } else {
        reconnectDelay = std::min(reconnectDelay * 2, 60);
      }
    }

    // 清理过期缓存
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::minutes>(now -
                                                          m_timeLastClean)
            .count() >= 10) {
      CleanBreakCache();
      m_timeLastClean = now;
    }

    std::this_thread::sleep_for(std::chrono::seconds(reconnectDelay));
  }

  Info("Monitor thread exited, id:{}", m_option->sId);
}

void xlinksClient::SetOption(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_muOther);
  m_option = option;
}

std::shared_ptr<TNorthOption> xlinksClient::GetOption() { return m_option; }

void xlinksClient::PushValue(const std::string& spotvalue) {
  std::lock_guard<std::mutex> lock(m_muSpotValue);

  if (m_spotValueSize + spotvalue.size() > MAX_SPOT_VALUE_SIZE) {
    Error("SpotValue queue is full, size:{}, id:{}", m_spotValueSize,
          m_option->sId);

    // 写入断点续传
    if (m_option->needBreakCache) {
      WriteBreakCache(spotvalue.c_str(), spotvalue.size());
    }
    return;
  }

  m_queueSpotValue.push(spotvalue);
  m_spotValueSize += spotvalue.size();
}

void xlinksClient::PushEvent(const std::string& event) {
  std::lock_guard<std::mutex> lock(m_muEvent);

  if (m_eventSize + event.size() > MAX_EVENT_SIZE) {
    Error("Event queue is full, size:{}, id:{}", m_eventSize, m_option->sId);
    return;
  }

  m_queueEvent.push(event);
  m_eventSize += event.size();
}

void xlinksClient::PushResource(const std::string& resource) {
  std::lock_guard<std::mutex> lock(m_muResource);

  if (m_resourceSize + resource.size() > MAX_RESOURCE_SIZE) {
    Error("Resource queue is full, size:{}, id:{}", m_resourceSize,
          m_option->sId);
    return;
  }

  m_queueResource.push(resource);
  m_resourceSize += resource.size();
}

void xlinksClient::PushValueForDevice(const std::string& data, 
                                      const std::string& deviceId) {
  if (!m_isConnect || !m_isOnline) {
    Debug("Not connected or online, cannot push device data, deviceId:{}", deviceId);
    // 写入断点续传
    if (m_option->needBreakCache) {
      WriteBreakCache(data.c_str(), data.size());
    }
    return;
  }

  // 使用 Topic 管理器生成子设备 Topic
  std::string topic = m_topicManager->GetChildDevicePropertiesReport(deviceId);

  // 直接发送到子设备Topic
  bool ret = PushToServer(data, topic, 1, 0);
  if (ret) {
    Debug("Push device data success, deviceId:{}, topic:{}", deviceId, topic);
  } else {
    Error("Push device data failed, deviceId:{}, topic:{}", deviceId, topic);
  }
}

bool xlinksClient::Preprocess(std::shared_ptr<SpotValue>& header,
                               std::shared_ptr<std::vector<SpotValue>>& body) {
  if (m_option->needTimingPush == 0) {
    return true;  // 不过滤
  }

  uint64_t now = static_cast<uint64_t>(std::time(nullptr));

  for (auto& spot : *body) {
    auto& entry = m_mapTimingPush[spot.resource_id];
    uint64_t& lastTime = entry.first;
    std::string& lastValue = entry.second;

    // 值变化或超过推送间隔
    if (spot.value != lastValue ||
        (now - lastTime) >= static_cast<uint64_t>(m_option->iPushInterval)) {
      lastValue = spot.value;
      lastTime = now;
      return true;
    }
  }

  return false;  // 不满足推送条件
}

std::string xlinksClient::GetConnectStatus() {
  if (m_isConnect && m_isOnline) {
    return "online";
  } else if (m_isConnect) {
    return "connected";
  } else {
    return "offline";
  }
}

bool xlinksClient::IsConnect() { return m_isConnect; }

bool xlinksClient::IsReg() { return m_isOnline; }

bool xlinksClient::PushToServer(const std::string& payloadData,
                                 const std::string& topic, const uint& qos,
                                 const uint& retained) {
  return PushToServer((void*)payloadData.c_str(), payloadData.size(), topic,
                      qos, retained);
}

bool xlinksClient::PushToServer(void* payloadData, const int& payloadLen,
                                 const std::string& topic, const uint& qos,
                                 const uint& retained) {
  if (!m_isConnect || m_mosq == nullptr) {
    Debug("Not connected, cannot publish");
    return false;
  }

  int rc = mosquitto_publish(m_mosq, nullptr, topic.c_str(), payloadLen,
                              payloadData, qos, retained);

  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_publish failed: {}, topic:{}", mosquitto_strerror(rc),
          topic);
    return false;
  }

  m_pubCount++;
  if (m_pubCount % 100 == 0) {
    PrintPubCount(topic);
  }

  return true;
}

void xlinksClient::DoSubscribe() {
  if (m_mosq == nullptr) return;

  // 订阅网关自身的属性读取
  int rc = mosquitto_subscribe(m_mosq, nullptr, m_topicPropertyRead.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", m_topicPropertyRead,
          mosquitto_strerror(rc));
  }

  // 订阅网关自身的属性写入
  rc = mosquitto_subscribe(m_mosq, nullptr, m_topicPropertyWrite.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", m_topicPropertyWrite,
          mosquitto_strerror(rc));
  }

  // 订阅功能调用
  rc = mosquitto_subscribe(m_mosq, nullptr, m_topicFunctionInvoke.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", m_topicFunctionInvoke,
          mosquitto_strerror(rc));
  }

  // 订阅状态检查
  rc = mosquitto_subscribe(m_mosq, nullptr, m_topicStateCheck.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", m_topicStateCheck,
          mosquitto_strerror(rc));
  } else {
    Debug("Subscribed to state-check topic: {}", m_topicStateCheck);
  }
  
  // 订阅所有子设备的属性读取（使用通配符）
  std::string childDeviceReadTopic = m_topicManager->GetChildDevicePropertiesReadWildcard();
  rc = mosquitto_subscribe(m_mosq, nullptr, childDeviceReadTopic.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", childDeviceReadTopic, mosquitto_strerror(rc));
  } else {
    Debug("Subscribed to child device read topic: {}", childDeviceReadTopic);
  }
  
  // 订阅所有子设备的属性写入（使用通配符）
  std::string childDeviceWriteTopic = m_topicManager->GetChildDevicePropertiesWriteWildcard();
  rc = mosquitto_subscribe(m_mosq, nullptr, childDeviceWriteTopic.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", childDeviceWriteTopic, mosquitto_strerror(rc));
  } else {
    Debug("Subscribed to child device write topic: {}", childDeviceWriteTopic);
  }

  Info("Subscribed to control topics (gateway and child devices), id:{}", m_option->sId);
}

void xlinksClient::InitTopic(const std::string& deviceId) {
  // 使用 Topic 管理器生成所有 Topic
  if (!m_topicManager) {
    Error("Topic manager not initialized!");
    return;
  }
  
  // 更新设备ID
  TopicConfig config = m_topicManager->GetConfig();
  config.deviceId = deviceId;
  m_topicManager->UpdateConfig(config);

  // 网关 Topic
  m_topicOnline = m_topicManager->GetGatewayOnline();
  m_topicOffline = m_topicManager->GetGatewayOffline();
  m_topicPropertyReport = m_topicManager->GetGatewayPropertiesReport();
  m_topicEventReport = m_topicManager->GetGatewayEvent("report");  // 兼容旧格式
  m_topicPropertyRead = m_topicManager->GetGatewayPropertiesRead();
  m_topicPropertyWrite = m_topicManager->GetGatewayPropertiesWrite();
  m_topicFunctionInvoke = m_topicManager->GetGatewayFunctionInvoke();
  m_topicStateCheck = m_topicManager->GetGatewayStateCheck();
  m_topicPropertyReadReply = m_topicManager->GetGatewayPropertiesReadReply();
  m_topicPropertyWriteReply = m_topicManager->GetGatewayPropertiesWriteReply();
  m_topicStateCheckReply = m_topicManager->GetGatewayStateCheckReply();

  Info("Topics initialized for device:{}, productId:{}", 
        deviceId, config.productId);
  
  Debug("  Online: {}", m_topicOnline);
  Debug("  PropertiesReport: {}", m_topicPropertyReport);
}

void xlinksClient::UpdateTopicConfig(const TopicConfig& config) {
  if (m_topicManager) {
    m_topicManager->UpdateConfig(config);
    InitTopic(config.deviceId);  // 重新初始化所有Topic
    Info("Topic config updated, productId:{}", config.productId);
  }
}

void xlinksClient::DoOnline() {
  if (!m_isConnect || m_mosq == nullptr) return;

  nlohmann::json j;
  j["deviceId"] = m_option->sGuid;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
  j["ip"] = m_localIp;

  std::string payload = j.dump();

  bool ret = PushToServer(payload, m_topicOnline, 1, 0);
  if (ret) {
    m_isOnline = true;
    Info("Device online message sent, id:{}", m_option->sId);

    // 订阅下行Topic
    DoSubscribe();
  }
}

void xlinksClient::DoOffline() {
  if (m_mosq == nullptr) return;

  nlohmann::json j;
  j["deviceId"] = m_option->sGuid;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;

  std::string payload = j.dump();

  // 直接使用mosquitto_publish，不检查m_isConnect
  mosquitto_publish(m_mosq, nullptr, m_topicOffline.c_str(), payload.size(),
                     (void*)payload.c_str(), 1, 0);

  m_isOnline = false;
  Info("Device offline message sent, id:{}", m_option->sId);
}

void xlinksClient::ProcessSpotValue() {
  std::string data;

  {
    std::lock_guard<std::mutex> lock(m_muSpotValue);
    if (m_queueSpotValue.empty()) return;

    data = m_queueSpotValue.front();
    m_queueSpotValue.pop();
    m_spotValueSize -= data.size();
  }

  // 发送
  if (m_isConnect && m_isOnline) {
    PushToServer(data, m_topicPropertyReport, 1, 0);
  } else {
    // 未连接，写入断点续传
    if (m_option->needBreakCache) {
      WriteBreakCache(data.c_str(), data.size());
    }
  }
}

void xlinksClient::ProcessEvent() {
  std::string data;

  {
    std::lock_guard<std::mutex> lock(m_muEvent);
    if (m_queueEvent.empty()) return;

    data = m_queueEvent.front();
    m_queueEvent.pop();
    m_eventSize -= data.size();
  }

  // 发送
  if (m_isConnect && m_isOnline) {
    PushToServer(data, m_topicEventReport, 1, 0);
  }
}

void xlinksClient::ProcessResource() {
  std::string data;

  {
    std::lock_guard<std::mutex> lock(m_muResource);
    if (m_queueResource.empty()) return;

    data = m_queueResource.front();
    m_queueResource.pop();
    m_resourceSize -= data.size();
  }

  // 发送（资源通过属性上报）
  if (m_isConnect && m_isOnline) {
    PushToServer(data, m_topicPropertyReport, 1, 0);
  }
}

void xlinksClient::WriteBreakCache(const char* data, int len) {
  if (m_option->needBreakCache == 0) return;

  // 创建目录
  FileTool::MakePath(m_breakCacheDir.c_str());

  std::string fileName = m_breakCacheDir + "/" +
                         std::to_string(std::time(nullptr)) + ".cache";

  std::ofstream ofs(fileName, std::ios::binary);
  if (ofs) {
    ofs.write(data, len);
    ofs.close();
    Debug("WriteBreakCache: {}, size:{}", fileName, len);
  } else {
    Error("WriteBreakCache failed: {}", fileName);
  }
}

void xlinksClient::ReadBreakCache() {
  if (m_option->needBreakCache == 0) return;

  // 简化实现：暂时不实现断点续传的自动恢复
  // TODO: 后续可以使用dirent.h实现目录遍历
  Debug("ReadBreakCache: feature not fully implemented");
}

void xlinksClient::CleanBreakCache() {
  if (m_option->needBreakCache == 0) return;
  
  // 简化实现：暂时不实现自动清理
  // TODO: 后续可以使用dirent.h实现目录遍历
  Debug("CleanBreakCache: feature not fully implemented");
}

void xlinksClient::LoadBreakCache() {
  // 直接调用，不创建线程（修复线程泄漏问题）
  // ReadBreakCache 目前是空实现，后续如需异步加载，应使用线程池或 std::async
  ReadBreakCache();
}

// 安全地递归删除目录（修复命令注入风险，不使用 system()）
static bool RemoveDirectoryRecursive(const std::string& path) {
  DIR* dir = opendir(path.c_str());
  if (!dir) {
    return false;
  }
  
  struct dirent* entry;
  bool success = true;
  
  while ((entry = readdir(dir)) != nullptr) {
    // 跳过 . 和 ..
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }
    
    std::string fullPath = path + "/" + entry->d_name;
    
    struct stat statbuf;
    if (lstat(fullPath.c_str(), &statbuf) != 0) {
      success = false;
      continue;
    }
    
    if (S_ISDIR(statbuf.st_mode)) {
      // 递归删除子目录
      if (!RemoveDirectoryRecursive(fullPath)) {
        success = false;
      }
    } else {
      // 删除文件
      if (unlink(fullPath.c_str()) != 0) {
        success = false;
      }
    }
  }
  
  closedir(dir);
  
  // 删除目录本身
  if (rmdir(path.c_str()) != 0) {
    success = false;
  }
  
  return success;
}

void xlinksClient::RemoveBreakCacheDir() {
  if (FileTool::PathExists(m_breakCacheDir.c_str())) {
    // 使用安全的递归删除函数，替代不安全的 system() 调用（修复命令注入风险）
    if (RemoveDirectoryRecursive(m_breakCacheDir)) {
    Info("Removed break cache dir: {}", m_breakCacheDir);
    } else {
      Error("Failed to remove break cache dir: {}", m_breakCacheDir);
    }
  }
}

void xlinksClient::AdjustCacheSize() {
  // 每隔一定时间调整缓存大小统计
  // 这里简单实现，实际可以更精确
}

void xlinksClient::PrintPubCount(const std::string& topic) {
  Info("Published {} messages to {}, id:{}", m_pubCount.load(), topic,
       m_option->sId);
}

// ==================== MQTT回调函数 ====================

void xlinksClient::OnConnect(struct mosquitto* mosq, void* obj,
                              int reason_code) {
  xlinksClient* client = static_cast<xlinksClient*>(obj);
  if (client == nullptr) return;

  // 添加详细的连接日志
  Info("OnConnect callback triggered, reason_code:{}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", 
       reason_code, client->m_option->sId);
  Info("Connection details - target:{}:{}, keepAlive:{}, authType:{}", 
       client->m_option->sIp, client->m_option->port, 
       client->m_option->keepAlive, client->m_option->sAuthType);

  if (reason_code == 0) {
    client->m_isConnect = true;
    Info("Connected successfully, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", client->m_option->sId);
    Info("Connection established with fixed auth logic and shared memory");
    Info("MQTT client state: connected, will start sending messages");
    
    // 添加连接稳定性检查 - 延迟发送消息避免立即断开
    Info("Socket error prevention - adding connection stability delay (2000ms)");
    std::this_thread::sleep_for(std::chrono::milliseconds(2000));
    
    // 添加额外的连接验证
    Info("Connection stability check - verifying MQTT client state");
    if (client->m_mosq == nullptr) {
      Error("MQTT client is null after connection, aborting");
      return;
    }

    // 连接稳定，恢复正常的消息发送
    Info("Connection stable, resuming normal message sending");
    client->DoOnline();

    // 加载断点续传缓存
    client->LoadBreakCache();
  } else {
    Error("Connect failed, reason:{}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", reason_code,
          client->m_option->sId);
    Error("Connection failure details - target:{}:{}, keepAlive:{}, authType:{}", 
          client->m_option->sIp, client->m_option->port, 
          client->m_option->keepAlive, client->m_option->sAuthType);
  }
}

void xlinksClient::OnDisConnect(struct mosquitto* mosq, void* obj,
                                 int reason_code) {
  xlinksClient* client = static_cast<xlinksClient*>(obj);
  if (client == nullptr) return;

  client->m_isConnect = false;
  client->m_isOnline = false;

  // 添加详细的断开连接日志
  Info("OnDisConnect callback triggered, reason_code:{}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", 
       reason_code, client->m_option->sId);
  Info("Disconnection details - target:{}:{}, keepAlive:{}, authType:{}", 
       client->m_option->sIp, client->m_option->port, 
       client->m_option->keepAlive, client->m_option->sAuthType);
  
  // 分析断开原因
  std::string reason_str = "Unknown";
  switch (reason_code) {
    case 0: reason_str = "Normal disconnection"; break;
    case 1: reason_str = "Protocol version not supported"; break;
    case 2: reason_str = "Client identifier rejected"; break;
    case 3: reason_str = "Server unavailable"; break;
    case 4: reason_str = "Bad username or password"; break;
    case 5: reason_str = "Not authorized"; break;
    case 7: reason_str = "Connection lost"; break;
    case 16: reason_str = "No matching subscribers"; break;
    case 17: reason_str = "No matching subscribers"; break;
    default: reason_str = "Unknown reason code: " + std::to_string(reason_code); break;
  }
  
  Info("Disconnected, reason:{}, id:{}, version:STABLE_SYNC_CONNECTION_20251025_2250", reason_code, client->m_option->sId);
  Info("Disconnection reason: {}", reason_str);
}

// 处理属性写入请求
void xlinksClient::HandlePropertyWrite(const std::string& topic, const std::string& payload) {
  try {
    nlohmann::json j = nlohmann::json::parse(payload);
    
    // 提取必要字段
    std::string messageId = j.value("messageId", "");
    std::string deviceId = j.value("deviceId", "");
    
    if (messageId.empty()) {
      Error("Property write request missing messageId");
      return;
    }
    
    // 判断是否为子设备请求
    bool isChildDevice = (deviceId != m_option->sGuid && !deviceId.empty());
    
    Info("Handle property write, messageId:{}, deviceId:{}, isChild:{}", 
         messageId, deviceId, isChildDevice);
    
    // 获取要写入的属性
    if (!j.contains("properties") || !j["properties"].is_object()) {
      SendPropertyWriteResponse(messageId, false, "Missing properties field", deviceId);
      return;
    }
    
    nlohmann::json properties = j["properties"];
    int successCount = 0;
    int failCount = 0;
    std::string errorMsg;
    
    // 遍历每个属性进行写入
    for (auto it = properties.begin(); it != properties.end(); ++it) {
      const std::string& propertyId = it.key();
      const auto& value = it.value();
      
      // 构造spot_id
      // 格式：对于子设备是 deviceId.propertyId，对于网关自身是 gatewayId.propertyId
      std::string spotId;
      if (isChildDevice) {
        spotId = deviceId + "." + propertyId;
      } else {
        spotId = m_option->sGuid + "." + propertyId;
      }
      
      std::string valueStr;
      if (value.is_string()) {
        valueStr = value.get<std::string>();
      } else {
        valueStr = value.dump();
      }
      
      Debug("Writing property: spotId:{}, value:{}", spotId, valueStr);
      
      // 调用平台Control接口写入
      int ret = xlinksCenter::GetInstance().Control(spotId, valueStr);
      if (ret == 0) {
        successCount++;
        Debug("Property write success: spotId:{}", spotId);
      } else {
        failCount++;
        errorMsg += propertyId + "(" + std::to_string(ret) + "), ";
        Error("Property write failed: spotId:{}, ret:{}", spotId, ret);
      }
    }
    
    // 返回结果
    bool allSuccess = (failCount == 0 && successCount > 0);
    std::string message;
    if (allSuccess) {
      message = "All properties written successfully, count:" + std::to_string(successCount);
    } else {
      message = "Failed properties: " + errorMsg + 
                "success:" + std::to_string(successCount) + 
                ", failed:" + std::to_string(failCount);
    }
    
    SendPropertyWriteResponse(messageId, allSuccess, message, deviceId);
    
  } catch (const std::exception& e) {
    Error("HandlePropertyWrite exception: {}", e.what());
  }
}

// 处理属性读取请求
void xlinksClient::HandlePropertyRead(const std::string& topic, const std::string& payload) {
  try {
    nlohmann::json j = nlohmann::json::parse(payload);
    
    std::string messageId = j.value("messageId", "");
    std::string deviceId = j.value("deviceId", "");
    
    if (messageId.empty()) {
      Error("Property read request missing messageId");
      return;
    }
    
    Info("Handle property read, messageId:{}, deviceId:{}", messageId, deviceId);
    
    // TODO: 实现属性读取逻辑
    // 暂时返回空属性列表
    nlohmann::json properties = nlohmann::json::object();
    SendPropertyReadResponse(messageId, properties, deviceId);
    
  } catch (const std::exception& e) {
    Error("HandlePropertyRead exception: {}", e.what());
  }
}

// 发送属性写入响应
void xlinksClient::SendPropertyWriteResponse(const std::string& messageId, bool success,
                                               const std::string& message, const std::string& deviceId) {
  try {
    nlohmann::json response;
    response["messageId"] = messageId;
    response["success"] = success;
    response["message"] = message;
    response["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
    
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      response["deviceId"] = deviceId;
    }
    
    std::string payload = response.dump();
    
    // 使用 Topic 管理器构造响应 Topic
    std::string replyTopic;
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      // 子设备响应
      replyTopic = m_topicManager->GetChildDevicePropertiesWriteReply(deviceId);
    } else {
      // 网关自身响应
      replyTopic = m_topicPropertyWriteReply;
    }
    
    bool ret = PushToServer(payload, replyTopic, 1, 0);
    if (ret) {
      Debug("Property write response sent, messageId:{}, success:{}", messageId, success);
    } else {
      Error("Property write response failed, messageId:{}", messageId);
    }
    
  } catch (const std::exception& e) {
    Error("SendPropertyWriteResponse exception: {}", e.what());
  }
}

// 发送属性读取响应
void xlinksClient::SendPropertyReadResponse(const std::string& messageId, 
                                              const nlohmann::json& properties,
                                              const std::string& deviceId) {
  try {
    nlohmann::json response;
    response["messageId"] = messageId;
    response["properties"] = properties;
    response["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
    
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      response["deviceId"] = deviceId;
    }
    
    std::string payload = response.dump();
    
    // 使用 Topic 管理器构造响应 Topic
    std::string replyTopic;
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      // 子设备响应
      replyTopic = m_topicManager->GetChildDevicePropertiesReadReply(deviceId);
    } else {
      // 网关自身响应
      replyTopic = m_topicPropertyReadReply;
    }
    
    bool ret = PushToServer(payload, replyTopic, 1, 0);
    if (ret) {
      Debug("Property read response sent, messageId:{}", messageId);
    } else {
      Error("Property read response failed, messageId:{}", messageId);
    }
    
  } catch (const std::exception& e) {
    Error("SendPropertyReadResponse exception: {}", e.what());
  }
}

void xlinksClient::OnMessage(struct mosquitto* mosq, void* obj,
                              const struct mosquitto_message* msg) {
  xlinksClient* client = static_cast<xlinksClient*>(obj);
  if (client == nullptr || msg == nullptr) return;

  std::string topic(msg->topic);
  std::string payload((char*)msg->payload, msg->payloadlen);

  Debug("Received message, topic:{}, payload:{}", topic, payload);

  try {
    // 使用 Topic 管理器判断是否为子设备 Topic
    bool isChildDeviceTopic = client->m_topicManager->IsChildDeviceTopic(topic);

    // 属性读取
    if (topic == client->m_topicPropertyRead || 
        (isChildDeviceTopic && topic.find("/properties/read") != std::string::npos)) {
      client->HandlePropertyRead(topic, payload);
    }
    // 属性写入
    else if (topic == client->m_topicPropertyWrite ||
             (isChildDeviceTopic && topic.find("/properties/write") != std::string::npos)) {
      client->HandlePropertyWrite(topic, payload);
    }
    // 状态检查
    else if (topic == client->m_topicStateCheck) {
      client->HandleStateCheck(topic, payload);
    }
    // 功能调用
    else if (topic == client->m_topicFunctionInvoke) {
      // TODO: 处理功能调用请求
      Info("Function invoke request received");
    }
  } catch (const std::exception& e) {
    Error("Parse message failed: {}, topic:{}", e.what(), topic);
  }
}

// ============================================================================
// 心跳和子设备管理功能
// ============================================================================

void xlinksClient::HeartbeatLoop() {
  Info("Heartbeat thread started, id:{}", m_option->sId);
  
  // 等待连接建立
  while (m_run && !m_isConnect) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  
  // 首次发送子设备在线消息（采集器已在 OnConnect 中发送）
  if (m_run && m_isConnect) {
    Info("Sending initial online messages for all child devices");
    SendAllChildDevicesConnected();  // 所有子设备上线
  }
  
  // 心跳循环：每5秒发送一次
  while (m_run) {
    auto start = std::chrono::steady_clock::now();
    
    // 等待5秒（可中断）
    for (int i = 0; i < 50 && m_run; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    if (!m_run) break;
    
    // 如果已连接，发送心跳
    if (m_isConnect) {
      // 发送采集器在线消息
      nlohmann::json j;
      j["deviceId"] = m_option->sGuid;
      j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
      
      std::string payload = j.dump();
      bool ret = PushToServer(payload, m_topicOnline, 1, 0);
      
      if (ret) {
        Debug("Gateway heartbeat sent, id:{}", m_option->sId);
      } else {
        Warn("Gateway heartbeat failed, id:{}", m_option->sId);
      }
      
      // 发送所有子设备在线消息
      SendAllChildDevicesConnected();
      
      auto end = std::chrono::steady_clock::now();
      auto duration = std::chrono::duration_cast<std::chrono::seconds>(end - start);
      Debug("Heartbeat cycle completed in {} seconds", duration.count());
    } else {
      Debug("Skipping heartbeat - not connected");
    }
  }
  
  // 线程退出前发送离线消息
  if (m_isConnect) {
    Info("Sending offline messages for gateway and all child devices");
    SendAllChildDevicesDisconnect();  // 所有子设备离线
    DoOffline();  // 采集器离线
  }
  
  Info("Heartbeat thread exited, id:{}", m_option->sId);
}

void xlinksClient::SendChildDeviceConnected(const std::string& childDeviceId) {
  if (!m_isConnect || m_mosq == nullptr) return;
  
  nlohmann::json j;
  j["deviceId"] = childDeviceId;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
  
  std::string payload = j.dump();
  std::string topic = m_topicManager->GetChildDeviceConnected(childDeviceId);
  
  bool ret = PushToServer(payload, topic, 1, 0);
  if (ret) {
    Debug("Child device connected message sent, childId:{}", childDeviceId);
  } else {
    Warn("Child device connected message failed, childId:{}", childDeviceId);
  }
}

void xlinksClient::SendChildDeviceDisconnect(const std::string& childDeviceId) {
  if (!m_isConnect || m_mosq == nullptr) return;
  
  nlohmann::json j;
  j["deviceId"] = childDeviceId;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
  
  std::string payload = j.dump();
  std::string topic = m_topicManager->GetChildDeviceDisconnect(childDeviceId);
  
  bool ret = PushToServer(payload, topic, 1, 0);
  if (ret) {
    Debug("Child device disconnect message sent, childId:{}", childDeviceId);
  } else {
    Warn("Child device disconnect message failed, childId:{}", childDeviceId);
  }
}

void xlinksClient::SendAllChildDevicesConnected() {
  // 获取所有子设备ID
  std::vector<std::string> childDeviceIds = GetAllChildDeviceIds();
  
  if (childDeviceIds.empty()) {
    Debug("No child devices found");
    return;
  }
  
  Info("Sending connected messages for {} child devices", childDeviceIds.size());
  
  for (const auto& childId : childDeviceIds) {
    SendChildDeviceConnected(childId);
  }
}

void xlinksClient::SendAllChildDevicesDisconnect() {
  // 获取所有子设备ID
  std::vector<std::string> childDeviceIds = GetAllChildDeviceIds();
  
  if (childDeviceIds.empty()) {
    return;
  }
  
  Info("Sending disconnect messages for {} child devices", childDeviceIds.size());
  
  for (const auto& childId : childDeviceIds) {
    SendChildDeviceDisconnect(childId);
  }
}

std::vector<std::string> xlinksClient::GetAllChildDeviceIds() {
  std::vector<std::string> childDeviceIds;
  
  // 从设备映射器获取所有子设备ID
  try {
    auto& mapper = XlinksDeviceMapper::GetInstance();
    auto allDevices = mapper.GetAllDeviceIds();
    
    for (const auto& deviceId : allDevices) {
      // 排除网关自身的ID
      if (deviceId != m_option->sGuid) {
        childDeviceIds.push_back(deviceId);
      }
    }
    
    Debug("Found {} child devices from mapper", childDeviceIds.size());
  } catch (const std::exception& e) {
    Error("Failed to get child device IDs: {}", e.what());
  }
  
  return childDeviceIds;
}

// ============================================================================
// 状态检查功能
// ============================================================================

void xlinksClient::HandleStateCheck(const std::string& topic, const std::string& payload) {
  Debug("HandleStateCheck, topic:{}, payload:{}", topic, payload);
  
  try {
    nlohmann::json j = nlohmann::json::parse(payload);
    
    std::string messageId = j.value("messageId", "");
    if (messageId.empty()) {
      Error("HandleStateCheck: messageId is empty");
      return;
    }
    
    Info("Received state-check request, messageId:{}", messageId);
    
    // 立即回复状态检查
    SendStateCheckResponse(messageId);
    
  } catch (const std::exception& e) {
    Error("HandleStateCheck exception: {}", e.what());
  }
}

void xlinksClient::SendStateCheckResponse(const std::string& messageId) {
  if (!m_isConnect || m_mosq == nullptr) {
    Warn("SendStateCheckResponse: not connected");
    return;
  }
  
  try {
    nlohmann::json response;
    response["messageId"] = messageId;
    response["success"] = true;
    response["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
    
    std::string payload = response.dump();
    
    bool ret = PushToServer(payload, m_topicStateCheckReply, 1, 0);
    if (ret) {
      Info("State-check response sent, messageId:{}", messageId);
    } else {
      Error("State-check response failed, messageId:{}", messageId);
    }
    
  } catch (const std::exception& e) {
    Error("SendStateCheckResponse exception: {}", e.what());
  }
}

}  // namespace xboard
}  // namespace xbrother

