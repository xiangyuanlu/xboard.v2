#include "nats_client_mgr.h"

namespace xbrother {
namespace xboard {
NatsClientMgr::NatsClientMgr(/* args */) {}

NatsClientMgr::~NatsClientMgr() {}

int NatsClientMgr::AddClient(const XnorthOption& option) {
  std::lock_guard<std::mutex> lock(m_mu);
  std::shared_ptr<NatsClient> client = std::make_shared<NatsClient>();
  client->init(option.target(), "foo");
  std::cout << "NatsClientMgr::AddClient 2" << std::endl;
  m_mapAddr2client[option.target()] = client;
  return 0;
}

std::unordered_map<std::string, std::shared_ptr<NatsClient>>& NatsClientMgr::GetAllClient() { return m_mapAddr2client; }

int NatsClientMgr::DeClient(const XnorthOption& option) {
  std::lock_guard<std::mutex> lock(m_mu);
  auto iter = m_mapAddr2client.find(option.target());
  if (iter->second != nullptr) {
    m_mapAddr2client.erase(option.target());
    return 0;
  }
  return -1;
}

std::shared_ptr<NatsClient> NatsClientMgr::GetClient(const XnorthOption& option) {
  std::lock_guard<std::mutex> lock(m_mu);
  auto iter = m_mapAddr2client.find(option.target());
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

}  // namespace xboard
}  // namespace xbrother