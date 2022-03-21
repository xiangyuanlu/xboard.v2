#include "nats_client_mgr.h"

namespace xbrother {
namespace xboard {
NatsClientMgr::NatsClientMgr(/* args */) {}

NatsClientMgr::~NatsClientMgr() {}

bool NatsClientMgr::AddClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  // std::shared_ptr<NatsClient> client = std::make_shared<NatsClient>(option);
  /*   if (client->Init() && client->Connect()) {
      client->Start();
      m_mapAddr2client[option->sGuid] = client;
      return true;
    } else {
      Error("{} client init failed, param:%s", __FUNCTION__, option->sGuid);
    } */

  return false;
}

bool NatsClientMgr::DeClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sGuid);
  if (iter->second != nullptr) {
    // iter->second->Stop();
    m_mapAddr2client.erase(option->sGuid);
    return true;
  } else {
    Error("{} can not find this target:%s", __FUNCTION__, option->sGuid);
  }
  return false;
}

std::shared_ptr<NatsClient> NatsClientMgr::GetClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sGuid);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

std::unordered_map<std::string, std::shared_ptr<NatsClient>>& NatsClientMgr::GetAllClient() { return m_mapAddr2client; }

}  // namespace xboard
}  // namespace xbrother