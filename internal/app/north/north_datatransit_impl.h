#pragma once

#include <mutex>

#include "internal/pkg/config/datatransitconf.h"
#include "internal/pkg/platform/platform.h"

#ifdef GRPC
#include "internal/app/north/cli/grpc_cli.h"
#endif

namespace xbrother {
namespace xboard {

//接收北向代理数据的中转站，采用回调方式
class NorthDataTransitLocal : public INorthPlatform {
 public:
  NorthDataTransitLocal();
  ~NorthDataTransitLocal();

  static NorthDataTransitLocal *Instance() {
    static NorthDataTransitLocal dt;
    return &dt;
  }

  void Init(INorthPlatform *pl, DataTransitConf *dtConf);

  int SubscribeValue(std::shared_ptr<IQueue> &queue) override;

  void UnSubscribeValue(const std::shared_ptr<IQueue> &queue) override;

  int SubscribeEvent(std::shared_ptr<IQueue> &queue) override;

  void UnSubscribeEvent(const std::shared_ptr<IQueue> &queue) override;

  int GetSnapValue(const std::vector<std::string> &ids,
                   std::vector<SpotValue> &values) override;

  int GetHistoryValue(std::vector<std::string> &ids, uint64_t begin,
                      uint64_t end,
                      std::unordered_map<std::string, std::vector<SpotValue>>
                          &res2values) override;

  int Control(const std::string &spot_id, const std::string &value) override;
  int EventConfir(const std::string &eventID, const string &type) override;

  IBlobPusher *BlobPusherCreate() override;
  int BlobPusherDestory(IBlobPusher *bp) override;
  int LssuedAlarmRule(const std::string &reId, std::string &rule,
                      const std::string &type, const std::string &op) override;

 private:
  std::once_flag runOnce_;  //初始化标志
  INorthPlatform *north_;   //北向APP，用以回调
};

#ifdef GRPC
//接收北向代理数据的中转站，采用RPC方式
class NorthDataTransitRemote : public INorthPlatform {
 public:
  NorthDataTransitRemote();
  ~NorthDataTransitRemote();

  static NorthDataTransitRemote *Instance() {
    static NorthDataTransitRemote dt;
    return &dt;
  }

  void Init(INorthPlatform *pl, DataTransitConf *dtConf);

  int SubscribeValue(std::shared_ptr<IQueue> &queue) override;

  void UnSubscribeValue(const std::shared_ptr<IQueue> &queue) override;

  int SubscribeEvent(std::shared_ptr<IQueue> &queue) override;

  void UnSubscribeEvent(const std::shared_ptr<IQueue> &queue) override;

  int GetSnapValue(const std::vector<std::string> &ids,
                   std::vector<SpotValue> &values) override;

  int GetHistoryValue(std::vector<std::string> &ids, uint64_t begin,
                      uint64_t end,
                      std::unordered_map<std::string, std::vector<SpotValue>>
                          &res2values) override;

  int Control(const std::string &spot_id, const std::string &value) override;
  int EventConfir(const std::string &eventID, const string &type) override;
  int LssuedAlarmRule(const std::string &reId, std::string &rule,
                      const std::string &type, const std::string &op) override;

 private:
  //检查连接状态
  bool checkAlive(NorthGrpcCli *c);

 private:
  std::once_flag runOnce_;                 //初始化标志
  DataTransitConf *cfg_;                   //中转站配置
  std::shared_ptr<NorthGrpcCli> grpcCli_;  // rpc连接
};
#endif

}  // namespace xboard
}  // namespace xbrother
