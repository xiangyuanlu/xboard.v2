// 每一种运营商的B接口，实际上是一个独立的xxxB接口，northName和protocol均不相同
#pragma once
#include <thread>

#include "alarm/b_alarm_mgr.h"
#include "b_client_mgr.h"
#include "b_conf.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "storage/b_storage_mgr.h"
#include "webservice/soap_server.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class SpotCache;

//负责北向B接口调度
class BCenter {
 public:
  static BCenter& GetInstance() {
    static BCenter instance;
    return instance;
  }
  BCenter() = default;
  BCenter(const BCenter&) = delete;
  BCenter& operator=(const BCenter&) = delete;
  BCenter(std::shared_ptr<BClientMgr> clientMgr);

 public:
  template <typename TServer, typename TClientMgr>
  int InitNorth(const std::string& northName, INorthPlatform* pl);

  int UpdateOption(const XnorthOption& option);
  int RefreshOption(const XnorthOption& option);
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);

  int LssuedAlarmRule(const std::string& reId, std::string& rule, const std::string& type, const std::string& op);

 public:
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);
  void UpdateValue(const std::shared_ptr<SpotValue> boardValue,
                   const std::shared_ptr<std::vector<SpotValue>> spotValues);

  void PushEvent(std::shared_ptr<EventInfo> eventInfo);

  void AlarmRuleTest();

  void StorageRuleTest();

  std::unique_ptr<BClientMgr>& GetClientMgr() { return m_clientMgr; }
  const std::shared_ptr<BNorthConf>& GetConfig() { return m_cfg; }

 private:
  int StartThreads();
  void StopThreads();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  void RecvEvent();

  int SubscribeSpotValue();
  int SubscribeEvent();

 private:
  std::shared_ptr<BNorthConf> m_cfg;  //配置(配置文件
  std::string m_northName;            //北向名称，即运营商B接口名称

  INorthPlatform* m_pl;  //框架回调指针

  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // 平台spotvalue队列(测点值数组指针)
  std::shared_ptr<xbrother::IQueue> m_eventQueue;  // event缓存
  std::shared_ptr<SpotCache> m_spotCache;          //测点值缓存

  std::unique_ptr<BClientMgr> m_clientMgr;  //客户端管理
  std::unique_ptr<SoapServer> m_server;     //服务端

  std::shared_ptr<BAlarmMgr> m_alarmMgr;
  std::shared_ptr<StorageMgr> m_storageMgr;

  //维护持久运行的线程，以防止多起

  std::thread m_valueThread;    // spotvalue处理线程
  std::thread m_eventThread;    // events处理线程
  std::atomic<bool> m_runFlag;  //整个北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother
