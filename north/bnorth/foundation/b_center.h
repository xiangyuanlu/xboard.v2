
#pragma once
#include <nlohmann/json.hpp>
#include <thread>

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
  static BCenter& GetInstance() {
    static BCenter instance;
    return instance;
  }
  BCenter(const BCenter&) = delete;
  BCenter& operator=(const BCenter&) = delete;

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

 public:
 private:
  BCenter();
  int Stop();

  int StartValueThread();
  void StopValueThread();
  //从平台收取测点值 单独线程
  void RecvSpotValue();

 private:
  INorthPlatform* m_pl;  //框架回调指针

  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // spotvalue缓存

  std::thread m_valueThread;    // spotvalue处理线程
  std::atomic<bool> m_runFlag;  //整个北向的运行状态
  nlohmann::json m_option;      //所有北向的配置
};

}  // namespace xboard
}  // namespace xbrother
