#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "north/common/debug_logger.h"
#include "north/util/north_define.h"
#include "north/util/xshm.h"
#include "pkg/boarddef/spot_value.h"
#include "xlinks_client.h"
#include "xlinks_client_mgr.h"
#include "xlinks_types.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::north::XnorthOption;

class xlinksClient;
class xlinksClientMgr;

// xlinks 中心调度器
class xlinksCenter {
 public:
  // 单例模式
  static xlinksCenter& GetInstance() {
    static xlinksCenter instance;
    return instance;
  }

  ~xlinksCenter();
  xlinksCenter(const xlinksCenter&) = delete;
  xlinksCenter& operator=(const xlinksCenter&) = delete;

 public:
  // 框架接口（由 interface.cpp 调用）
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int StartOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  int RefreshOption(const XnorthOption& option);
  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                      const std::string& params, std::string& result);
  int DebugConnectionNorth(std::string& params);

 public:
  // 下行控制接口
  int Control(const std::string& spot_id, const std::string& value);
  int AdvancedExecutor(const std::string& request, std::string& response);
  int EventConfirm(const std::string& eventID, const std::string& type);

 private:
  xlinksCenter();

  // 初始化共享内存（从xweb获取资源信息）
  bool InitShm();
  // 初始化订阅测点值
  bool InitSubSpotValue();
  // 初始化订阅事件
  bool InitSubEvent();

  // 数据接收线程
  void RecvSpotValue();
  void RecvEvent();
  void RecvResource();

  // 数据分发
  void PushValue(std::shared_ptr<SpotValue> header,
                 std::shared_ptr<std::vector<SpotValue>> body);
  void PushEvent(std::shared_ptr<EventInfo> eventInfo);
  void PushResource(const std::string& resource,
                    const std::string& resource_transform,
                    const std::string& id = "");

  // 通知xweb推送资源
  void NotifyXwebPushResource(xlinksClient* client, bool needclear = true);

  // 启动/停止线程
  void StartThreads();
  void StopThreads();

  // 配置转换
  std::shared_ptr<TNorthOption> TransferOption(const XnorthOption& option);

 private:
  // 调试日志
  std::shared_ptr<DebugLogger> logger;

  // 客户端管理器
  std::shared_ptr<xlinksClientMgr> m_clientMgr;

  // 平台接口
  INorthPlatform* m_pl;

  // 共享内存
  IShm* m_xwebShm;

  // 消息队列
  std::shared_ptr<xbrother::IQueue> m_valueQueue;
  std::shared_ptr<xbrother::IQueue> m_eventQueue;

  // 线程控制标志
  bool m_runSpotValue;
  bool m_runEvent;
  bool m_runResource;

  // 互斥锁
  std::mutex m_mutex;
  std::mutex m_muResource;
  std::mutex m_muEvent;
};

}  // namespace xboard
}  // namespace xbrother

