#pragma once

#include <chrono>
#include <cinatra.hpp>
#include <iostream>
#include <memory>
#include <queue>
#include <string>
#include <thread>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "internal/pkg/util/valuetrans.h"
#include "kuaiMqtt_client.h"
#include "kuaiMqtt_def/kuaiMqtt_conf.h"
// #include "mqtt_client_mgr.h"
#include "north/common/debug_logger.h"
#include "north/util/north_define.h"
#include "north/util/north_util.h"
#include "north/util/xshm.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::north::XnorthOption;

class KuaiMqttClient;
class MqttClientMgr;
//负责调度
class KuaiMqttCenter {
 private:
  std::shared_ptr<DebugLogger> logger;
  //连接管理器
  std::shared_ptr<KuaiMqttClient> mqttClient;
  //框架回调指针
  INorthPlatform* m_pl;
  //控制锁
  std::mutex m_mutex;
  //测点信息锁
  std::mutex m_muResource;
  //测点信息锁
  std::mutex m_muEvent;
  //测点值线程控制
  bool m_runSpotValue;
  //测点值线程控制
  bool m_runEvent;
  //测点信息线程控制
  bool m_runResource;
  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_valueQueue;
  std::shared_ptr<xbrother::IQueue> m_eventQueue;

  //接收数据线程
  std::thread thread_recv_spotvalue;
  //接收告警线程
  std::thread thread_recv_event;

 private:
  static KuaiMqttCenter* m_instance;
  KuaiMqttCenter(/* args */);

 public:
  //单例
  static KuaiMqttCenter& GetInstance() {
    static KuaiMqttCenter instance;
    return instance;
  }
  ~KuaiMqttCenter();
  KuaiMqttCenter(const KuaiMqttCenter&) = delete;
  KuaiMqttCenter& operator=(const KuaiMqttCenter&) = delete;

 public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  //在传入option时让北向检查是否需要更改option的option字段
  std::string CheckOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int StartOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  int RefreshOption(const XnorthOption& option);

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);
  int DebugConnectionNorth(std::string& params);

 public:
  //下行设置测点值
  int Control(const std::string& spot_id, const std::string& value);

  //下行路由接口
  int AdvancedExecutor(const std::string& request, std::string& response);
  //下行事件确认
  int EventConfir(const std::string& eventID, const std::string& type);

 public:
  //读取配置构建测定

  //初始化订阅测点信息，从平台接收测点信息
  bool InitSubSpotValue();
  //取消订阅测点
  void CancelSubSpotValue();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  //初始化订阅事件信息，从平台接收事件信息
  bool InitSubEvent();
  //从平台收取测点值 单独线程
  void RecvEvent();
  //共享内存收到了Xweb数据 单独线程
  void RevcResource();
  //推送测点配置信息
  void PushResource(const std::string& resource, const std::string& resource_transform, const std::string& id = "");
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);

  void PushEvent(std::shared_ptr<EventInfo> eventInfo);
  //通知web推送资源信息到共享内存中
  void NotifyXwebPushResource(KuaiMqttClient* client, bool needclear = true);
  //启动收取数据
  void StartThreads();
  //停止收取数据
  void StopThreads();
  //配置转换
  std::shared_ptr<KuaiMqttOption> TransterOption(const XnorthOption& option);
};

}  // namespace xboard
}  // namespace xbrother
