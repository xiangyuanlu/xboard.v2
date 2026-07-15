#pragma once

#include <mosquitto.h>
//
#include <stdint.h>

#include <atomic>
#include <chrono>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "internal/pkg/proto/event/event.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/proto/settingGroup/setting_group.pb.h"
#include "internal/pkg/proto/settingValues/setting.pb.h"
#include "internal/pkg/proto/substitute/substitute.pb.h"

#include "mqtt_center.h"
#include "north/util/file_util.h"
#include "north/util/mem_map_file.h"
#include "north/util/north_define.h"
#include "north/util/north_util.h"
#include "north/util/os_file.h"
#include "resource_sync_state.h"
#include "north/util/system.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/util/log/log.h"

typedef unsigned long long uint64;
using namespace std;
namespace xbrother {
namespace xboard {

#define MQTT_MAX_VALUE_LIST_SIZE (5 * 1024 * 1024)
#define MQTT_MAX_RESOURCE_LIST_SIZE (5 * 1024 * 1024)

/*
KE平台业务逻辑
1 连接
2 注册
3 推送测点信息
4 推送测点值
*/

class MqttClient {
 public:
  struct ResourceQueueItem {
    std::string payload;
    bool isEOF = false;
    bool commitSnapshot = false;
    bool commitPayload = false;
    int totalLen = 0;
    ResourceSyncState::ResourceBundle snapshot;
  };

  MqttClient() = delete;
  MqttClient(std::shared_ptr<TNorthOption> option);
  ~MqttClient();
  //初始化
  bool Init();
  //连接
  bool Connect();
  //断开连接，断开之后 client无法在连，待查看
  bool DisConnect();
  //重连
  bool ReConnect();
  //启动
  void Start();
  //停止
  void Stop();
  //设置配置
  void SetOption(std::shared_ptr<TNorthOption> option);
  //获取配置
  std::shared_ptr<TNorthOption> GetOption();
  //任务线程处理
  void Run();
  //监控
  void Monitor();

 public:
  //推送
  bool PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos, const uint& retained);
  bool PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos,
                    const uint& retained);
  //推送测点值
  void PushValue(const std::string& spotvalue);
  //推送事件
  void PushEvent(const std::string& event);
  // 预处理，定时推送过滤，预处理成功则推送，反之不推
  bool Preprocess(std::shared_ptr<SpotValue>& header, std::shared_ptr<std::vector<SpotValue>>& body);
  //推送测点信息
  void PushResource(const std::string& resource);
  void PushResource(const std::string& resource, ResourcePullMode mode);
  //订阅下行数据
  void DoSubscribe();
  //初始化业务接口
  void InitTopic(const std::string& sn);
  //注册
  void DoRegister();
  //处理测点信息缓存
  void ProccessResource();
  //处理测点值缓存
  void ProccessSpotValue();
  //处理事件值缓存
  void ProccessEvent();
  //处理设置测点和请求测点信息缓存
  void PreccessRespTopic();
  //调整缓存大小
  void AdjustCacheSize();
  //断点续传 写文件
  void WriteBreakCache(const char* data, int len);
  //断点续传 读文件
  void ReadBreakCache();
  //断点续传 清除过期缓存文件
  void CleanBreakCache();
  //清空mqtt对端所有测点信息
  void ClearResource();
  //将要响应给mqtt的应答放入缓存
  void PushRespTopic(const std::string& respTopic);
  //加载断点续传缓存文件
  void LoadBreakCache();
  //清除周期传送内存
  void ClearTimTimingPushMap();
  //测点队列是否满了 备用
  bool QueueSpotValueIsFull();
  //设置锁 备用
  void SetSpotValueMutex(bool lock);
  //是否需要睡眠
  void SleepCheck();
  //获取连接状态
  std::string GetConnectStatus();
  //构建注册信息
  std::string StringForRegister(std::string& sLocalIp);
  //打印
  void PrintPubCount(const std::string& topic);
  //清空持久化路径
  void RemoveBreakCacheDir();


 public:
  //获取成员变量函数
  mosquitto* GetMos();
  bool IsReg();
  bool IsConnect();
  bool IsNewVersionKE();
  void SetReg(bool reg, const std::string& token);
  void SetVersion(const std::string& ver);
  void SetConnect(bool flag);
  void UnStandardStep();
  void SetNotifyWebDev(bool notify);
  bool IsNotifyWebDev();
  void SetNeedPushDev(bool isNeed);
  bool IsNeedPushDev();
  bool IsPushedDev();
  void SetPushedDev(bool isPushed);
  int GetAllResourceSize();
  void BeginResourcePull(ResourcePullMode mode);
  ResourcePullMode GetResourcePullMode();
  bool IsResourceIncrementalEnabled();
  bool IsResourceSyncReady();
  void ResetResourceSyncState();
  bool IsResourcePushInFlight();

 public:
  //断开连接回调
  static void OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code);
  //连接回调
  static void OnConnect(struct mosquitto* mosq, void* obj, int reason_code);
  //发布回调
  static void OnPublish(struct mosquitto* mosq, void* obj, int mid);
  //订阅回调
  static void OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos);
  //订阅到数据回调
  static void OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg);
  //日志回调（用于调试 mosquitto 内部行为）
  static void OnLog(struct mosquitto* mosq, void* obj, int level, const char* str);

 private:
  //配置
  std::shared_ptr<TNorthOption> m_option;
  //用于打印
  int m_pubCount;
  //连接标识
  bool m_isConnect;
  //注册标识
  bool m_isRegister;

  //上层版本
  std::string m_version;
  //注册返回
  std::string m_token;
  //KE 返回的特性标识，用于判断是否支持标准 QoS 1
  std::string m_feature;
  //线程对象
  std::thread m_threadRun;
  //监控线程
  std::thread m_threadMonitor;
  //启动标识
  bool m_run;
  //断点续传路径
  std::string m_breakCacheDir;

 private:
  mosquitto* m_mosq;

 public:
  //业务topic
  std::string m_topicPubReg;
  std::string m_topicPubSpotValue;
  std::string m_topicPubEvent;
  std::string m_topicPubResource;
  std::string m_topicSubSetSpotValue;
  std::string m_topicPubSetSpotValue;
  std::string m_topicSubGetResource;
  std::string m_topicPubGetResource;
  std::string m_topicSubSetEvent;
  std::string m_topicPubSetEvent;
  std::string m_topicPubHistory;
  std::string m_topicSubListSettingGroups;
  std::string m_topicPubListSettingGroups;
  std::string m_topicSubGetSettingGroupPreset;
  std::string m_topicPubGetSettingGroupPreset;
  std::string m_topicSubGetEnableSettingGroupPreset;
  std::string m_topicPubGetEnableSettingGroupPreset;
  std::string m_topicSubBeginUpdateSettingGroupPreset;
  std::string m_topicPubBeginUpdateSettingGroupPreset;
  std::string m_topicSubCommitUpdateSettingGroupPreset;
  std::string m_topicPubCommitUpdateSettingGroupPreset;
  std::string m_topicSubEnableSettingGroupPreset;
  std::string m_topicPubEnableSettingGroupPreset;
  std::string m_topicSubListSetPoints;
  std::string m_topicPubListSetPoints;
  std::string m_topicSubBatchUpdateSetPoints;
  std::string m_topicPubBatchUpdateSetPoints;
  std::string m_topicSubBatchEnableSubstitutes;
  std::string m_topicPubBatchEnableSubstitutes;
  std::string m_topicSubBatchDisableSubstitutes;
  std::string m_topicPubBatchDisableSubstitutes;
  std::string m_topicSubBatchUpdateSubstitutes;
  std::string m_topicPubBatchUpdateSubstitutes;

 private:
  //测点信息缓存
  std::queue<std::string> m_queueSpotValue;
  //事件信息缓存
  std::queue<std::string> m_queueEvent;
  //测点值缓存
  std::queue<ResourceQueueItem> m_queueResource;
  //设置测点值和请求测点信息缓存响应
  std::queue<std::string> m_queueRespTopic;
  //测点值字节大小
  int m_spotValueSize;
  //测点值字节大小
  int m_eventSize;
  //测点信息字节大小
  int m_resourceSize;
  //测点信息缓存锁
  std::mutex m_muSpotValue;
  //事件信息缓存锁
  std::mutex m_muEvent;
  //测点值缓存锁
  std::mutex m_muResource;
  //处理应答缓存锁
  std::mutex m_muRespTopic;
  //其他锁
  std::mutex m_muOther;
  //计数锁
  std::mutex m_muPubCount;
  //断点续传文件锁
  std::mutex m_muReadCache;
  //测点缓存是否满足锁
  std::mutex m_muSpotvalueIsfull;
  //所有测点信息长度
  int m_allResourceSize;
  //本地ip
  std::string m_localIp;
  //优化测点值发送
  std::chrono::time_point<std::chrono::steady_clock> m_lastSpotValueProcTime;
  //优化事件发送
  std::chrono::time_point<std::chrono::steady_clock> m_lastEventProcTime;
  //定时推送功能：当前命令中的点上次被推送时的时间和状态
  unordered_map<string, std::pair<uint64, int>> m_mapTimingpush;
  unordered_map<string, std::tuple<int, std::string, uint64>> m_mapTimingpush2;

  //历史数据文件未读取的偏移位置
  unordered_map<string, int> m_fileOffset;
  //测点缓存是否已经满了
  bool m_queueSpotValueIsFull;
  //清除过期数据时间
  std::chrono::_V2::steady_clock::time_point m_timeLastClean;
  bool localBreakCache;
  std::atomic<bool> m_isNotifyWebDev;
  std::atomic<bool> m_isNeedPushDev;
  std::atomic<bool> m_PushDev;
  // 资源推送进行中标记：BeginResourcePull 置位，@EOF/无变化/失败时清除，防止 Monitor 误触
  std::atomic<bool> m_resourcePushInFlight{false};
  std::atomic<int> m_resourcePullMode;
  std::shared_ptr<ResourceSyncState> m_resourceSyncState;
  ResourceSyncState::ResourceBundle m_pendingFullSnapshot;
  ResourceSyncState::ResourceBundle m_pendingReconnectSnapshot;
  
  // ========== ACK 等待机制相关 ==========
  std::atomic<int> m_historyMsgMid{0};          // 记录发送的历史数据消息 ID
  std::atomic<int> m_lastAckMid{0};             // 记录收到的最后一个 ACK 的 mid
  std::mutex m_muHistoryAck;                    // 保护 ACK 等待的互斥锁
  std::condition_variable m_cvHistoryAck;       // ACK 等待的条件变量
  
  // 辅助函数：获取线程 ID 字符串（用于日志）
  static std::string GetThreadIdStr();

  // ========== 全量推送标记持久化（persistPushState） ==========
  std::string PushStateFilePath() const;
  void LoadPushState();
  void SavePushState();
  void ClearPushState();
};

  //参数打包构成通用接口的参数
  std::string packageParam(const std::string& param,const std::string& url,const std::string& request);
}  // namespace xboard

}  // namespace xbrother
