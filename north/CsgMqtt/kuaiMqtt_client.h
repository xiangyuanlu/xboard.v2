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
#include <string>
#include <thread>
#include <tuple>

#include "internal/pkg/proto/event/event.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/proto/settingGroup/setting_group.pb.h"
#include "internal/pkg/proto/settingValues/setting.pb.h"
#include "internal/pkg/proto/substitute/substitute.pb.h"
#include "kuaiMqtt_center.h"
#include "kuaiMqtt_def/kuaiMqtt_conf.h"
#include "north/util/file_util.h"
#include "north/util/mem_map_file.h"
#include "north/util/north_define.h"
#include "north/util/north_util.h"
#include "north/util/os_file.h"
#include "north/util/system.h"
#include "pkg/boarddef/spot_value.h"
#include "pkg/util/log/log.h"
#include "resource_mgr.h"

typedef unsigned long long uint64;
using namespace std;
namespace xbrother {
namespace xboard {

#define MQTT_MAX_VALUE_LIST_SIZE 262144     //(1024 * 256)
#define MQTT_MAX_RESOURCE_LIST_SIZE 102400  //(1024 * 100)

/*
Kuai平台业务逻辑
1 连接
2 注册
3 推送测点信息
4 推送测点值
5 推告警
6 定时发告警心跳
*/

class KuaiMqttClient {
 public:
  KuaiMqttClient();
  KuaiMqttClient(std::shared_ptr<KuaiMqttOption> option);
  ~KuaiMqttClient();
  //初始化
  bool Init();
  //连接
  bool Connect();
  //断开连接，断开之后 client无法在连，待查看
  bool DisConnect();
  //重连
  bool ReConnect();
  //启动
  bool Start();
  //停止
  void Stop();
  //设置配置
  void SetOption(std::shared_ptr<KuaiMqttOption> option);
  //获取配置
  std::shared_ptr<KuaiMqttOption> GetOption();
  //任务线程处理
  void Run();
  //定时推送配置和心跳
  void Monitor();
  //定时将测点数据推入发送队列
  void PushDataInterval();

 public:
  //推送
  bool PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos, bool retained);
  bool PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos,
                    bool retained);
  //推送测点值
  void PushValue(const std::shared_ptr<SpotValue>& boardInfo, const std::shared_ptr<std::vector<SpotValue>>& spotValues);
  //推送事件
  void PushEvent(const std::string& event);


  //注册
  void DoRegister();
  //处理测点信息缓存
  void ProccessResource();
  //处理测点值缓存
  void ProccessSpotValue();
  //处理事件值缓存
  void ProccessEvent();

  //获取连接状态
  std::string GetConnectStatus();

  //打印
  void PrintPubCount(const std::string& topic);

  //是否已导入配置
  bool getImportFlag();

  //检查并推送采集器配置
  void CheckAndPushAU02Info();
  //检查并推送告警心跳
  void CheckAndPushAlarmKeepAlive();

 public:
  //获取成员变量函数
  mosquitto* GetMos();
  bool IsReg();
  bool IsConnect();
  bool GetStatus();  //北向状态
  bool IsNewVersionKE();
  void SetReg(bool reg, const std::string& token);
  void SetVersion(const std::string& ver);
  void SetConnect(bool flag);
  std::string GetResourceFilePath();
  std::string GetTemResourceFilePath();
  void MoveTemResourceFile();
  bool CheckTemFile(std::string& result);
  void CleanTemFile();
  //检查文件是否存在,不存在则生成
  void CheckResource();

  void SleepCheck();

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

 private:
  //配置
  std::shared_ptr<KuaiMqttOption> m_option;
  //连接标识
  bool m_isConnect;
  //注册标识
  bool m_isRegister;

  //线程对象
  std::thread m_threadRun;
  //监控线程
  std::thread m_threadMonitor;

  std::thread m_threadPush;
  //启动标识
  bool m_run;
  //上一次推送时间
  int64_t lastPushTime;

 private:
  mosquitto* m_mosq;

 public:
 private:
  bool importFlag;  //文件导入标识
  //事件信息缓存json格式
  std::queue<std::string> m_queueEvent;
  //设备数据缓存json格式
  std::queue<std::pair<std::string, std::string>> m_queueDeviceValue;

  //设置测点值和请求测点信息缓存响应
  std::queue<std::string> m_queueRespTopic;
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
  // std::mutex m_muReadCache;
  //测点缓存是否满足锁
  std::mutex m_muSpotvalueIsfull;
  //本地ip
  std::string m_localIp;
  //优化测点值发送
  std::chrono::time_point<std::chrono::steady_clock> m_lastSpotValueProcTime;
  //优化事件发送
  std::chrono::time_point<std::chrono::steady_clock> m_lastEventProcTime;
  //资源管理
  std::shared_ptr<ResourceMgr> resourceMgr;
  //主题集，按设备来创建
  std::unordered_map<std::string, std::string> deviceTopics;
  //采集器信息推送时间戳
  uint64_t au02InfoTimestamp;

  //告警心跳时间戳，整点推送
  uint64_t alarmKeepAliveTimestamp;
};

//参数打包构成通用接口的参数
std::string packageParam(const std::string& param, const std::string& url, const std::string& request);
}  // namespace xboard

}  // namespace xbrother
