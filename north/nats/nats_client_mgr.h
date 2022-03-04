#pragma once

#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "nats_client.h"
#include "internal/pkg/proto/north/north.pb.h"

using internal::pkg::proto::north::XnorthOption;

namespace xbrother {
namespace xboard {

class NatsClient;
class NatsClientMgr {
  private:
  std::unordered_map<std::string, std::shared_ptr<NatsClient>> m_mapAddr2client;
  std::mutex m_mu;

  public:
  NatsClientMgr(/* args */);
  ~NatsClientMgr();

  int AddClient(const XnorthOption& option);
  int DeClient(const XnorthOption& option);
  std::shared_ptr<NatsClient> GetClient(const XnorthOption& option);
  std::unordered_map<std::string, std::shared_ptr<NatsClient>>& GetAllClient();
};

}  // namespace xboard
}  // namespace xbrother
