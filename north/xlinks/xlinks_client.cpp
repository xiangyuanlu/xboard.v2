#include "xlinks_client.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

#include "north/util/file_util.h"
#include "north/util/north_util.h"
#include "north/util/os_file.h"
#include "north/util/shell_util.h"
#include "north/util/system.h"
#include "xlinks_center.h"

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

  // 获取本地IP
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp.empty()) {
    m_localIp = NorthUtil::getLocalIp();
  }

  // 设置用户名和密码（如果需要）
  if (!m_option->sGuid.empty()) {
    mosquitto_username_pw_set(m_mosq, m_option->sGuid.c_str(),
                               m_option->sPassword.c_str());
  }

  // 异步连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(),
                                    m_option->port, m_option->keepAlive);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_connect_async failed: {}", mosquitto_strerror(rc));
    return false;
  }

  Info("Connecting to {}:{}, id:{}", m_option->sIp, m_option->port,
       m_option->sId);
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
  Info("Reconnecting, id:{}", m_option->sId);

  m_isConnect = false;
  m_isOnline = false;

  int rc = mosquitto_reconnect_async(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_reconnect_async failed: {}", mosquitto_strerror(rc));
    return false;
  }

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

  // 构建子设备专用Topic
  // 格式：/xlinks-iot/{gatewayId}/device/{deviceId}/properties/report
  std::string topic = "/xlinks-iot/" + m_option->sGuid + 
                     "/device/" + deviceId + "/properties/report";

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
  
  // 订阅所有子设备的属性读取（使用通配符）
  std::string childDeviceReadTopic = "/xlinks-iot/" + m_option->sGuid + "/device/+/properties/read";
  rc = mosquitto_subscribe(m_mosq, nullptr, childDeviceReadTopic.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", childDeviceReadTopic, mosquitto_strerror(rc));
  } else {
    Debug("Subscribed to child device read topic: {}", childDeviceReadTopic);
  }
  
  // 订阅所有子设备的属性写入（使用通配符）
  std::string childDeviceWriteTopic = "/xlinks-iot/" + m_option->sGuid + "/device/+/properties/write";
  rc = mosquitto_subscribe(m_mosq, nullptr, childDeviceWriteTopic.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Subscribe {} failed: {}", childDeviceWriteTopic, mosquitto_strerror(rc));
  } else {
    Debug("Subscribed to child device write topic: {}", childDeviceWriteTopic);
  }

  Info("Subscribed to control topics (gateway and child devices), id:{}", m_option->sId);
}

void xlinksClient::InitTopic(const std::string& deviceId) {
  // xlinks物联网平台Topic规范
  std::string prefix = "/xlinks-iot/" + deviceId;

  // 设备上线/离线
  m_topicOnline = prefix + "/online";
  m_topicOffline = prefix + "/offline";

  // 属性上报
  m_topicPropertyReport = prefix + "/properties/report";

  // 事件上报
  m_topicEventReport = prefix + "/events/report";

  // 属性读取（订阅）
  m_topicPropertyRead = prefix + "/properties/read";

  // 属性写入（订阅）
  m_topicPropertyWrite = prefix + "/properties/write";

  // 功能调用（订阅）
  m_topicFunctionInvoke = prefix + "/function/invoke";
  
  // 属性读取响应
  m_topicPropertyReadReply = prefix + "/properties/read/reply";
  
  // 属性写入响应
  m_topicPropertyWriteReply = prefix + "/properties/write/reply";

  Debug("Topics initialized for device:{}", deviceId);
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
  auto func = [this]() { ReadBreakCache(); };
  std::thread th(func);
  th.detach();
}

void xlinksClient::RemoveBreakCacheDir() {
  if (FileTool::PathExists(m_breakCacheDir.c_str())) {
    std::string cmd = "rm -rf " + m_breakCacheDir;
    system(cmd.c_str());
    Info("Removed break cache dir: {}", m_breakCacheDir);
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

  if (reason_code == 0) {
    client->m_isConnect = true;
    Info("Connected successfully, id:{}", client->m_option->sId);

    // 发送上线消息
    client->DoOnline();

    // 加载断点续传缓存
    client->LoadBreakCache();
  } else {
    Error("Connect failed, reason:{}, id:{}", reason_code,
          client->m_option->sId);
  }
}

void xlinksClient::OnDisConnect(struct mosquitto* mosq, void* obj,
                                 int reason_code) {
  xlinksClient* client = static_cast<xlinksClient*>(obj);
  if (client == nullptr) return;

  client->m_isConnect = false;
  client->m_isOnline = false;

  Info("Disconnected, reason:{}, id:{}", reason_code, client->m_option->sId);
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
    for (auto& [propertyId, value] : properties.items()) {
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
    
    // 构造响应Topic
    std::string replyTopic;
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      // 子设备响应
      replyTopic = "/xlinks-iot/" + m_option->sGuid + "/device/" + deviceId + "/properties/write/reply";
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
    
    // 构造响应Topic
    std::string replyTopic;
    if (!deviceId.empty() && deviceId != m_option->sGuid) {
      // 子设备响应
      replyTopic = "/xlinks-iot/" + m_option->sGuid + "/device/" + deviceId + "/properties/read/reply";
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
    // 检查是否为子设备Topic
    std::string devicePattern = "/xlinks-iot/" + client->m_option->sGuid + "/device/";
    bool isChildDeviceTopic = (topic.find(devicePattern) == 0);
    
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
    // 功能调用
    else if (topic == client->m_topicFunctionInvoke) {
      // TODO: 处理功能调用请求
      Info("Function invoke request received");
    }
  } catch (const std::exception& e) {
    Error("Parse message failed: {}, topic:{}", e.what(), topic);
  }
}

}  // namespace xboard
}  // namespace xbrother

