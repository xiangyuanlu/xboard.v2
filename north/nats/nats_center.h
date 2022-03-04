#pragma once

#include <iostream>
#include <memory>
#include <string>

#include "north_util.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "nats_client.h"
#include "nats_client_mgr.h"
#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class NatsClientMgr;
//负责调度
class NatsCenter {
  private:
  //业务变量
  std::shared_ptr<NatsClientMgr> m_clientMgr;
  INorthPlatform* m_pl;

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

  public:
  //框架接口
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  //int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int PushValue(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  int PushResource2(){return 0;}
  // int StartOption(const XnorthOption& option);
  // int StopOption(const XnorthOption& option);
};
typedef std::shared_ptr<NatsCenter> NatsCenterPtr;

}  // namespace xboard
}  // namespace xbrother
