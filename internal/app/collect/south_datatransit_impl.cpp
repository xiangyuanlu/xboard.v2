#include "internal/app/collect/south_datatransit_impl.h"

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

SouthDataTransitLocal::SouthDataTransitLocal() : collector_(nullptr) {}

SouthDataTransitLocal::~SouthDataTransitLocal() {}

void SouthDataTransitLocal::Init(ISouthPlatform *pl, DataTransitConf *dtConf) {
  std::call_once(runOnce_, [=] { collector_ = pl; });
}

int SouthDataTransitLocal::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
  //回调平台接口
  return collector_->PushValue(bv, svs);
}

int SouthDataTransitLocal::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
  //回调平台接口
  return collector_->PullValue(ids, svs);
}

int SouthDataTransitLocal::Control(const std::string &spot_id, const std::string &value) {
  //回调平台接口
  return collector_->Control(spot_id, value);
}

IBlobPusher *SouthDataTransitLocal::BlobPusherCreate() {
  //回调平台接口
  return collector_->BlobPusherCreate();
}

int SouthDataTransitLocal::BlobPusherDestory(IBlobPusher *blobPusher) {
  //回调平台接口
  return collector_->BlobPusherDestory(blobPusher);
}
int SouthDataTransitLocal::GetCollectConfig(std::unordered_map<std::string, std::string> &config) {
  //回调平台接口
  return collector_->GetCollectConfig(config);
}

int SouthDataTransitLocal::AdvanceRPCSouth(const std::string &requestJson, std::string &response){
    return collector_->AdvanceRPCSouth(requestJson,response);
}

int SouthDataTransitLocal::AdvanceRPCNorth(const std::string &requestJson, std::string &response){
    return collector_->AdvanceRPCNorth(requestJson,response);
}

#ifdef GRPC
SouthDataTransitRemote::SouthDataTransitRemote() : cfg_(nullptr) {}

SouthDataTransitRemote::~SouthDataTransitRemote() {}

void SouthDataTransitRemote::Init(ISouthPlatform *pl, DataTransitConf *dtConf) {
  //准备参数并创建rpc连接池
  std::call_once(runOnce_, [&] {
    cfg_ = dtConf;
#ifdef LIBGO
    pool_ = std::make_shared<co::ConnectionPool<CollectGrpcCli>>([=] { return new CollectGrpcCli(cfg_->remote.ip, cfg_->remote.port); }, nullptr,
                                                                 cfg_->remote.maxConnection, cfg_->remote.maxIdleConnection);
    pool_->Reserve(cfg_->remote.reserveConnection);
    if (cfg_->remote.checkAliveOnGet) checkAliveOnGetFunc_ = std::bind(&SouthDataTransitRemote::checkAlive, this, std::placeholders::_1);
    if (cfg_->remote.checkAliveOnPut) checkAliveOnPutFunc_ = std::bind(&SouthDataTransitRemote::checkAlive, this, std::placeholders::_1);
#else
					grpcCli_ = std::make_shared<CollectGrpcCli>(cfg_->remote.ip, cfg_->remote.port);
#endif
  });
}

int SouthDataTransitRemote::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
#ifdef LIBGO
  if (pool_ == nullptr) {
#else
  if (grpcCli_ == nullptr) {
#endif
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

#ifdef LIBGO
  //获取一个连接，等待一段时间，如果没有可用则返回空指针
  auto connPtr = pool_->Get(std::chrono::milliseconds(cfg_->remote.getConnectionTimeout), checkAliveOnGetFunc_, checkAliveOnPutFunc_);
  if (connPtr == nullptr) {
    Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
    return DATATRANSIT_RPC_FULL_ERROR;
  }

  //主动归还连接
  co_defer[&] { connPtr.reset(); };

  //向rpc服务器推送测点数据
  int ret = connPtr->PushValue(bv, svs);
#else
  int ret = grpcCli_->PushValue(bv, svs);
#endif
  if (ret != SUCCESS_X) {
    Error("PushValue failed:{}", getErrMsg(ret));
    return ret;
  }
  return SUCCESS_X;
}

int SouthDataTransitRemote::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
#ifdef LIBGO
  if (pool_ == nullptr) {
#else
  if (grpcCli_ == nullptr) {
#endif
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

#ifdef LIBGO
  //获取一个连接，等待一段时间，如果没有可用则返回空指针
  auto connPtr = pool_->Get(std::chrono::milliseconds(cfg_->remote.getConnectionTimeout), checkAliveOnGetFunc_, checkAliveOnPutFunc_);
  if (connPtr == nullptr) {
    Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
    return DATATRANSIT_RPC_FULL_ERROR;
  }

  //主动归还连接
  co_defer[&] { connPtr.reset(); };

  //向rpc服务器拉取测点数据
  int ret = connPtr->PullValue(ids, svs);
#else
  int ret = grpcCli_->PullValue(ids, svs);
#endif
  if (ret != SUCCESS_X) {
    Error("PullValue failed:{}", getErrMsg(ret));
    return ret;
  }
  return SUCCESS_X;
}

int SouthDataTransitRemote::Control(const std::string &spot_id, const std::string &value) {
#ifdef LIBGO
  if (pool_ == nullptr) {
#else
  if (grpcCli_ == nullptr) {
#endif
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

#ifdef LIBGO
  //获取一个连接，等待一段时间，如果没有可用则返回空指针
  auto connPtr = pool_->Get(std::chrono::milliseconds(cfg_->remote.getConnectionTimeout), checkAliveOnGetFunc_, checkAliveOnPutFunc_);
  if (connPtr == nullptr) {
    Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
    return DATATRANSIT_RPC_FULL_ERROR;
  }

  //主动归还连接
  co_defer[&] { connPtr.reset(); };

  //向rpc服务器拉取测点数据
  int ret = connPtr->Control(spot_id, value);
#else
  int ret = grpcCli_->Control(spot_id, value);
#endif
  if (ret != SUCCESS_X) {
    Error("Control failed:{}", getErrMsg(ret));
    return ret;
  }
  return SUCCESS_X;
}

bool SouthDataTransitRemote::checkAlive(CollectGrpcCli *c) { return c->IsAlive(); }
#endif

}  // namespace xboard
}  // namespace xbrother
