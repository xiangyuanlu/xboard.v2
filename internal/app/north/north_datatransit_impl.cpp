#include "internal/app/north/north_datatransit_impl.h"

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

NorthDataTransitLocal::NorthDataTransitLocal() : north_(nullptr) {}

NorthDataTransitLocal::~NorthDataTransitLocal() {}

void NorthDataTransitLocal::Init(INorthPlatform *pl, DataTransitConf *dtConf) {
  std::call_once(runOnce_, [=] { north_ = pl; });
}

int NorthDataTransitLocal::SubscribeValue(std::shared_ptr<IQueue> &queue) {
  //回调平台接口
  return north_->SubscribeValue(queue);
}

void NorthDataTransitLocal::UnSubscribeValue(
    const std::shared_ptr<IQueue> &queue) {
  //回调平台接口
  north_->UnSubscribeValue(queue);
}

int NorthDataTransitLocal::SubscribeEvent(std::shared_ptr<IQueue> &queue) {
  //回调平台接口
  return north_->SubscribeEvent(queue);
}

void NorthDataTransitLocal::UnSubscribeEvent(
    const std::shared_ptr<IQueue> &queue) {
  //回调平台接口
  north_->UnSubscribeEvent(queue);
}

int NorthDataTransitLocal::GetSnapValue(const std::vector<std::string> &ids,
                                        std::vector<SpotValue> &values) {
  //回调平台接口
  return north_->GetSnapValue(ids, values);
}

int NorthDataTransitLocal::GetHistoryValue(
    std::vector<std::string> &ids, uint64_t begin, uint64_t end,
    std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
  //回调平台接口
  return north_->GetHistoryValue(ids, begin, end, res2values);
}

int NorthDataTransitLocal::Control(const std::string &spot_id,
                                   const std::string &value) {
  //回调平台接口
  return north_->Control(spot_id, value);
}

int NorthDataTransitLocal::EventConfir(const std::string &eventID,
                                       const string &type) {
  //回调平台接口
  return north_->EventConfir(eventID, type);
}

IBlobPusher *NorthDataTransitLocal::BlobPusherCreate() {
  return north_->BlobPusherCreate();
}
int NorthDataTransitLocal::BlobPusherDestory(IBlobPusher *bp) {
  return north_->BlobPusherDestory(bp);
}
int NorthDataTransitLocal::LssuedAlarmRule(const std::string &reId, std::string &rule, const std::string &type,
                                           const std::string &op) {
  return north_->LssuedAlarmRule(reId, rule, type, op);
}

#ifdef GRPC
NorthDataTransitRemote::NorthDataTransitRemote() : cfg_(nullptr) {}

NorthDataTransitRemote::~NorthDataTransitRemote() {}

void NorthDataTransitRemote::Init(INorthPlatform *pl, DataTransitConf *dtConf) {
  //准备参数并创建rpc连接池
  std::call_once(runOnce_, [&] {
    cfg_ = dtConf;
    grpcCli_ =
        std::make_shared<NorthGrpcCli>(cfg_->remote.ip, cfg_->remote.port);
  });
}

int NorthDataTransitRemote::SubscribeValue(std::shared_ptr<IQueue> &queue) {
  //暂不实现，北向接口直接绕过北向平台订阅MQ的队列
  return SUCCESS_X;
}

void NorthDataTransitRemote::UnSubscribeValue(
    const std::shared_ptr<IQueue> &queue) {
  //暂不实现，北向接口直接绕过北向平台订阅MQ的队列
}
int NorthDataTransitLocal::SubscribeEvent(std::shared_ptr<IQueue> &queue) {
  return SUCCESS_X;
}

void NorthDataTransitLocal::UnSubscribeEvent(
    const std::shared_ptr<IQueue> &queue) {}

int NorthDataTransitRemote::GetSnapValue(const std::vector<std::string> &ids,
                                         std::vector<SpotValue> &values) {
  if (grpcCli_ == nullptr) {
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

  int ret = grpcCli_->GetSnapValue(ids, values);
  if (ret != SUCCESS_X) {
    Error("GetSnapValue failed:{}", getErrMsg(ret));
  }
  return ret;
}

int NorthDataTransitRemote::GetHistoryValue(
    std::vector<std::string> &ids, uint64_t begin, uint64_t end,
    std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
  if (grpcCli_ == nullptr) {
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

  int ret = grpcCli_->GetHistoryValue(ids, begin, end, res2values);
  if (ret != SUCCESS_X) {
    Error("GetHistoryValue failed:{}", getErrMsg(ret));
  }
  return ret;
}

int NorthDataTransitRemote::Control(const std::string &spot_id,
                                    const std::string &value) {
  if (grpcCli_ == nullptr) {
    Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
    return MEMORY_FULL_ERROR;
  }

  int ret = grpcCli_->Control(spot_id, value);
  if (ret != SUCCESS_X) {
    Error("Control failed:{}", getErrMsg(ret));
  }
  return ret;
}

int NorthDataTransitRemote::EventConfir(const std::string &eventID,
                                        const string &type) {
  //回调平台接口
  return SUCCESS_X;
}

bool NorthDataTransitRemote::checkAlive(NorthGrpcCli *c) {
  return c->IsAlive();
}
int NorthDataTransitRemote::LssuedAlarmRule(const std::string &reId, std::string &rule, const std::string &type,
                                            const std::string &op) {
  return SUCCESS_X;
}
#endif

}  // namespace xboard
}  // namespace xbrother
