
#pragma once
#include <nlohmann/json.hpp>
#include <thread>

#include "alarm/b_alarm_mgr.h"
#include "b_client_mgr.h"
#include "b_server.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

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
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int StartOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int RefreshOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                      const std::string& params, std::string& result);

  int LssuedAlarmRule(const std::string& reId, std::string& rule, const std::string& type, const std::string& op);

 public:
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);

  void PushEvent(std::shared_ptr<EventInfo> eventInfo);

  void AlarmRuleTest();

  void StorageRuleTest();

 private:
  void StartThreads();
  void StopThreads();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  void RecvEvent();
  bool InitSubSpotValue();
  bool InitSubEvent();

 private:
  bool m_runSpotValue;
  bool m_runEvent;
  INorthPlatform* m_pl;  //框架回调指针
  std::shared_ptr<BClientMgr> m_clientMgr;
  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_eventQueue;  // event缓存
  std::shared_ptr<BAlarmMgr> m_alarmMgr;
  std::shared_ptr<StorageMgr> m_storageMgr;

  std::thread m_valueThread;    // spotvalue处理线程
  std::thread m_eventThread;    // events处理线程
  std::atomic<bool> m_runFlag;  //整个北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother
