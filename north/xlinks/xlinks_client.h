#pragma once

#include <mosquitto.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>

#include "internal/pkg/proto/north/north.pb.h"
#include "north/util/north_define.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/util/log/log.h"
#include "third_party/nlohmann_json-3.9.1/single_include/nlohmann/json.hpp"
#include "xlinks_types.h"
#include "xlinks_config.h"
#include "xlinks_topic.h"

namespace xbrother {
namespace xboard {

class xlinksCenter;

// xlinks 客户端类
class xlinksClient {
 public:
  xlinksClient() = delete;
  explicit xlinksClient(std::shared_ptr<TNorthOption> option);
  ~xlinksClient();

  // 初始化
  bool Init();
  // 连接
  bool Connect();
  // 断开连接
  bool DisConnect();
  // 重连
  bool ReConnect();
  // 启动
  void Start();
  // 停止
  void Stop();

  // 设置/获取配置
  void SetOption(std::shared_ptr<TNorthOption> option);
  std::shared_ptr<TNorthOption> GetOption();

  // 主运行循环
  void Run();
  // 监控线程
  void Monitor();
  // 心跳线程（每5秒发送在线状态）
  void HeartbeatLoop();

 public:
  // 推送测点值
  void PushValue(const std::string& spotvalue);
  // 推送事件
  void PushEvent(const std::string& event);
  // 推送资源（设备属性）
  void PushResource(const std::string& resource);
  
  // 网关模式：推送子设备数据（使用独立Topic）
  void PushValueForDevice(const std::string& data, const std::string& deviceId);

  // 预处理（定时推送过滤）
  bool Preprocess(std::shared_ptr<SpotValue>& header,
                  std::shared_ptr<std::vector<SpotValue>>& body);

  // 获取连接状态
  std::string GetConnectStatus();
  bool IsConnect();
  bool IsReg();
  
  // 清理断点续传缓存目录
  void RemoveBreakCacheDir();

 private:
  // 推送到服务器
  bool PushToServer(const std::string& payloadData, const std::string& topic,
                    const uint& qos, const uint& retained);
  bool PushToServer(void* payloadData, const int& payloadLen,
                    const std::string& topic, const uint& qos,
                    const uint& retained);

  // 订阅下行topic
  void DoSubscribe();
  // 初始化topic
  void InitTopic(const std::string& deviceId);
  // 更新Topic配置（用于动态切换Topic模式）
  void UpdateTopicConfig(const TopicConfig& config);
  // 设备注册/上线
  void DoOnline();
  // 设备离线
  void DoOffline();
  
  // 子设备连接/断开消息
  void SendChildDeviceConnected(const std::string& childDeviceId);
  void SendChildDeviceDisconnect(const std::string& childDeviceId);
  void SendAllChildDevicesConnected();
  void SendAllChildDevicesDisconnect();
  
  // 获取所有子设备ID列表
  std::vector<std::string> GetAllChildDeviceIds();

  // 处理各类缓存队列
  void ProcessSpotValue();
  void ProcessEvent();
  void ProcessResource();

  // 断点续传
  void WriteBreakCache(const char* data, int len);
  void ReadBreakCache();
  void CleanBreakCache();
  void LoadBreakCache();

  // 调整缓存大小
  void AdjustCacheSize();

  // 打印发布计数
  void PrintPubCount(const std::string& topic);
  
  // 下行控制处理
  void HandlePropertyWrite(const std::string& topic, const std::string& payload);
  void HandlePropertyRead(const std::string& topic, const std::string& payload);
  void HandleStateCheck(const std::string& topic, const std::string& payload);
  void SendPropertyWriteResponse(const std::string& messageId, bool success, 
                                  const std::string& message, const std::string& deviceId = "");
  void SendPropertyReadResponse(const std::string& messageId, const nlohmann::json& properties,
                                 const std::string& deviceId = "");
  void SendStateCheckResponse(const std::string& messageId);

 public:
  // MQTT回调函数
  static void OnConnect(struct mosquitto* mosq, void* obj, int reason_code);
  static void OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code);
  static void OnMessage(struct mosquitto* mosq, void* obj,
                        const struct mosquitto_message* msg);

 private:
  // 配置
  std::shared_ptr<TNorthOption> m_option;
  
  // Topic 管理器（新增）
  std::unique_ptr<XlinksTopic> m_topicManager;

  // MQTT客户端
  mosquitto* m_mosq;

  // 状态标志
  std::atomic<bool> m_isConnect;
  std::atomic<bool> m_isOnline;
  std::atomic<bool> m_run;
  std::atomic<int> m_pubCount;

  // 线程
  std::thread m_threadRun;
  std::thread m_threadMonitor;
  std::thread m_threadHeartbeat;  // 心跳线程

  // 断点续传路径
  std::string m_breakCacheDir;

  // Topic定义
  std::string m_topicOnline;           // 设备上线
  std::string m_topicOffline;          // 设备离线
  std::string m_topicPropertyReport;   // 属性上报
  std::string m_topicEventReport;      // 事件上报
  std::string m_topicPropertyRead;     // 属性读取（订阅）
  std::string m_topicPropertyWrite;    // 属性写入（订阅）
  std::string m_topicFunctionInvoke;   // 功能调用（订阅）
  std::string m_topicStateCheck;       // 状态检查（订阅）
  std::string m_topicPropertyReadReply;   // 属性读取响应
  std::string m_topicPropertyWriteReply;  // 属性写入响应
  std::string m_topicStateCheckReply;     // 状态检查响应

  // 数据缓存队列
  std::queue<std::string> m_queueSpotValue;
  std::queue<std::string> m_queueEvent;
  std::queue<std::string> m_queueResource;

  // 队列大小
  int m_spotValueSize;
  int m_eventSize;
  int m_resourceSize;

  // 互斥锁
  std::mutex m_muSpotValue;
  std::mutex m_muEvent;
  std::mutex m_muResource;
  std::mutex m_muOther;

  // 定时推送相关
  std::unordered_map<std::string, std::pair<uint64_t, std::string>>
      m_mapTimingPush;

  // 时间戳
  std::chrono::steady_clock::time_point m_lastSpotValueProcTime;
  std::chrono::steady_clock::time_point m_lastEventProcTime;
  std::chrono::steady_clock::time_point m_timeLastClean;

  // 本地IP
  std::string m_localIp;
};

}  // namespace xboard
}  // namespace xbrother

