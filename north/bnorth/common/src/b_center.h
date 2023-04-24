
#pragma once
#include <nlohmann/json.hpp>
#include <thread>

#include "b_client_mgr.h"
#include "b_server.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

//负责北向B接口调度
class BCenter {
 public:
  static BCenter& GetInstance() { return instance; }
  BCenter() = default;
  BCenter(const BCenter&) = delete;
  BCenter& operator=(const BCenter&) = delete;
  BCenter(std::shared_ptr<BHandler> hanlder,
          std::shared_ptr<BClientMgr> clientMgr);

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

  int LssuedAlarmRule(std::map<std::string, std::vector<JSRule>>& rules);

 private:
  int StartValueThread();
  void StopValueThread();
  //从平台收取测点值 单独线程
  void RecvSpotValue();

 private:
  static BCenter instance;
  INorthPlatform* m_pl;  //框架回调指针
  std::shared_ptr<BHandler> m_hanlder;
  std::shared_ptr<BClientMgr> m_clientMgr;
  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // spotvalue缓存

  std::thread m_valueThread;    // spotvalue处理线程
  std::atomic<bool> m_runFlag;  //整个北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother
