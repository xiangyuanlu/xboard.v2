#pragma once

#include <mutex>

#include "internal/pkg/config/agentsconf.h"
#include "internal/pkg/config/datatransitconf.h"
#include "pkg/boarddef/platform.h"

#ifdef GRPC
#include "internal/app/collect/cli/grpc_cli.h"
#endif

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#endif

namespace xbrother {
namespace xboard {

//接收采集代理数据的中转站，采用回调方式
class SouthDataTransitLocal : public ISouthPlatform {
  public:
  SouthDataTransitLocal();
  ~SouthDataTransitLocal();

  static SouthDataTransitLocal *Instance() {
    static SouthDataTransitLocal dt;
    return &dt;
  }

  void Init(ISouthPlatform *pl, DataTransitConf *dtConf);

  int PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) override;

  int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) override;

  int Control(const std::string &spot_id, const std::string &value) override;

  IBlobPusher *BlobPusherCreate() override;
  int BlobPusherDestory(IBlobPusher *blobPusher) override;
  int GetCollectConfig(std::unordered_map<std::string, std::string>&config) override;
  int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override;

 private:
  std::once_flag runOnce_;     //初始化标志
  ISouthPlatform *collector_;  //采集APP，用以回调
};

#ifdef GRPC
//接收采集代理数据的中转站，采用RPC方式
class SouthDataTransitRemote : public ISouthPlatform {
  public:
  SouthDataTransitRemote();
  ~SouthDataTransitRemote();

  static SouthDataTransitRemote *Instance() {
    static SouthDataTransitRemote dt;
    return &dt;
  }

  void Init(ISouthPlatform *pl, DataTransitConf *dtConf);

  int PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) override;

  int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) override;

  int Control(const std::string &spot_id, const std::string &value) override;
  int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) override;

 private:
  //检查连接状态
  bool checkAlive(CollectGrpcCli *c);

  private:
  std::once_flag runOnce_;  //初始化标志
  DataTransitConf *cfg_;    //中转站配置
#ifdef LIBGO
  std::shared_ptr<co::ConnectionPool<CollectGrpcCli>> pool_;            // rpc连接池
  co::ConnectionPool<CollectGrpcCli>::CheckAlive checkAliveOnGetFunc_;  //获取rpc连接检查函数
  co::ConnectionPool<CollectGrpcCli>::CheckAlive checkAliveOnPutFunc_;  //归还rpc连接检查函数
#else
  std::shared_ptr<CollectGrpcCli> grpcCli_;  // rpc连接
#endif
};
#endif

}  // namespace xboard
}  // namespace xbrother
