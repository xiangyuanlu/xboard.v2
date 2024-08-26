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
#include "mqtt_client.h"
#include "mqtt_client_mgr.h"
#include "north/common/debug_logger.h"
#include "north/util/north_define.h"
#include "north/util/north_util.h"
#include "north/util/xshm.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::north::XnorthOption;

class MqttClient;
class MqttClientMgr;
//负责调度
class MqttCenter {
 private:
  std::shared_ptr<DebugLogger> logger;
  //连接管理器
  std::shared_ptr<MqttClientMgr> m_clientMgr;
  //框架回调指针
  INorthPlatform* m_pl;
  //共享内存
  IShm* m_xwebShm;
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

 private:
  static MqttCenter* m_instance;
  MqttCenter(/* args */);

 public:
  //单例
  static MqttCenter& GetInstance() {
    static MqttCenter instance;
    return instance;
  }
  ~MqttCenter();
  MqttCenter(const MqttCenter&) = delete;
  MqttCenter& operator=(const MqttCenter&) = delete;

 public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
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
  //初始化共享内存 主要获取测点信息
  bool InitShm();
  //初始化订阅测点信息，从平台接收测点信息
  bool InitSubSpotValue();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  //初始化订阅事件信息，从平台接收事件信息
  bool InitSubEvent();
  //从平台收取测点值 单独线程
  void RecvEvent();
  //共享内存收到了Xweb数据 单独线程
  void RevcResource();
  //推送北向系统信息
  void pushSystemInfo(std::shared_ptr<TNorthOption> mqttOpt);
  //推送测点配置信息
  void PushResource(const std::string& resource, const std::string& resource_transform, std::shared_ptr<MqttClient> cli, const std::string& id = "");
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);

  void PushEvent(std::shared_ptr<EventInfo> eventInfo);
  //通知web推送资源信息到共享内存中
  void NotifyXwebPushResource(MqttClient* client, bool needclear = true);
  //启动收取数据
  void StartThreads();
  //停止收取数据
  void StopThreads();
  //配置转换
  std::shared_ptr<TNorthOption> TransterOption(const XnorthOption& option);
};

}  // namespace xboard
}  // namespace xbrother
