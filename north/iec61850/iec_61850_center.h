#pragma once

#include <iostream>
#include <memory>
#include <string>

#include "iec_61850_server.h"
#include "iec_61850_server_mgr.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "internal/pkg/util/valuetrans.h"
#include "north_define.h"
#include "north_util.h"
#include "pkg/error/error_code.h"
//#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::north::XnorthOption;

class IecServerMgr;
//负责调度
class IecCenter {
 private:
  static IecCenter* m_instance;
  IecCenter(/* args */);

 public:
  //单例
  static IecCenter& GetInstance() {
    static IecCenter instance;
    return instance;
  }
  ~IecCenter();
  IecCenter(const IecCenter&) = delete;
  IecCenter& operator=(const IecCenter&) = delete;

 private:
  //框架回调指针
  INorthPlatform* m_pl;
  //控制器
  std::shared_ptr<IecServerMgr> m_serverMgr;
  //控制锁
  std::mutex m_mutex;
  //测点值线程控制
  bool m_runSpotValue;
  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_valueQueue;

 public:
  int Control(const std::string& spot_id, const std::string& value);
  //启动收取数据
  void StartThreads();
  //停止收取数据
  void StopThreads();
  //初始化订阅测点信息，从平台接收测点信息
  bool InitSubSpotValue();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header,
                 std::shared_ptr<std::vector<SpotValue>> body);
  //配置转换
  std::shared_ptr<TNorthOption> TransterOption(const XnorthOption& option);

 public:
  //框架接口
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int StartOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                      const std::string& params, std::string& result);
};

}  // namespace xboard
}  // namespace xbrother
