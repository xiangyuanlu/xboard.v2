#pragma once

#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "internal/pkg/util/valuetrans.h"
#include "nats_client.h"
#include "nats_client_mgr.h"
#include "north/common/debug_logger.h"
#include "north/util/north_define.h"
#include "north/util/north_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "third_party/ThreadPool/ThreadPool.h"
namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::north::ResourceStatus;
using internal::pkg::proto::north::Valpkg4Nats;
using internal::pkg::proto::north::ValpkgBundle4Nats;
using internal::pkg::proto::north::XnorthOption;

class NatsClientMgr;
//负责调度
class NatsCenter {
 private:
  static NatsCenter* m_instance;
  NatsCenter(/* args */);

 public:
  //单例
  static NatsCenter& GetInstance() {
    static NatsCenter instance;
    return instance;
  }
  ~NatsCenter();
  NatsCenter(const NatsCenter&) = delete;
  NatsCenter& operator=(const NatsCenter&) = delete;

 private:
  //框架回调指针
  INorthPlatform* m_pl;
  //控制器
  std::shared_ptr<NatsClientMgr> m_clientMgr;
  //控制锁
  std::mutex m_mutex;
  //测点值线程控制
  bool m_runSpotValue;
  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_valueQueue;

  std::shared_ptr<DebugLogger> logger;

  //线程池
  std::shared_ptr<ThreadPool> m_pool;

  //是否是新版本
  bool m_isNewVersion;
  //主题数量
  uint16_t m_topicCount;
  //最大发送时间间隔(ms)
  uint64_t m_timeInterval;
  //最大线程书
  uint16_t m_maxThread;

  std::vector<std::shared_ptr<NatsClient>> m_vecNatsClient;
  static thread_local uint64_t spotCount_;
  static thread_local uint64_t timestamp;
  static thread_local uint64_t timestamp_ms;
  static thread_local uint64_t buffSize_;
  static thread_local uint64_t lastBuffSize_;
  static thread_local ValpkgBundle4Nats valbd;
  std::vector<ValpkgBundle4Nats> m_vecVal;
  std::unordered_map<std::string, int> m_reid2ValIndex;
  std::vector<std::unique_ptr<std::mutex>> m_vecValLock;
  // test
  std::vector<uint64_t> m_threadSpotCount;
  std::set<std::string> m_setPrintId;

  bool ValueIsString(const std::string& value);

 public:
  //启动收取数据
  void StartThreads();
  //停止收取数据
  void StopThreads();
  //初始化订阅测点信息，从平台接收测点信息
  bool InitSubSpotValue();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);
  //配置转换
  std::shared_ptr<TNorthOption> TransterOption(const XnorthOption& option);
  //处理测点线程
  void ProcessSpotVaule(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body, int index);
  //添加一个设备的测点数据，数据达到指定大小才发送
  void AppendSpot(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body, int index);
  //系列化成pb格式
  std::string Encode2PB();

 public:
  //框架接口
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int StartOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);
  int DebugConnectionNorth(std::string& params);
};

}  // namespace xboard
}  // namespace xbrother
