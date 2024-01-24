#include "nats_client_mgr.h"

namespace xbrother {
namespace xboard {
NatsClientMgr::NatsClientMgr(/* args */) {}

NatsClientMgr::~NatsClientMgr() {}

bool NatsClientMgr::AddClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  std::shared_ptr<NatsClient> client = std::make_shared<NatsClient>(option);
  if (client->Init() /*&& client->Connect()*/) {
    client->Start();
    m_mapAddr2client[option->sId] = client;
    return true;
  } else {
    Error("{} client init or connect failed, option:{}", __FUNCTION__, option->ToString());
  }

  return false;
}

bool NatsClientMgr::DeClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sId);
  if (iter->second != nullptr) {
    m_mapAddr2client.erase(option->sId);
    return true;
  } else {
    Error("{} can not find this option:{}", __FUNCTION__, option->ToString());
  }
  return false;
}

std::shared_ptr<NatsClient> NatsClientMgr::GetClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sId);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

std::unordered_map<std::string, std::shared_ptr<NatsClient>>& NatsClientMgr::GetAllClient() { return m_mapAddr2client; }

void NatsClientMgr::ClearClient() {
  Info("ClearClient");
  std::lock_guard<std::mutex> lock(m_mutex);
  m_mapAddr2client.clear();
}

}  // namespace xboard
}  // namespace xbrother