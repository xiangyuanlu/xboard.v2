#include "xlinks_client_mgr.h"

namespace xbrother {
namespace xboard {

xlinksClientMgr::xlinksClientMgr() {}

xlinksClientMgr::~xlinksClientMgr() { ClearClient(); }

bool xlinksClientMgr::AddClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);

  if (m_mapAddr2client.find(option->sId) != m_mapAddr2client.end()) {
    Error("AddClient failed, client already exists, id:{}", option->sId);
    return false;
  }

  auto client = std::make_shared<xlinksClient>(option);
  if (!client->Init()) {
    Error("AddClient Init failed, id:{}", option->sId);
    return false;
  }

  client->Start();
  m_mapAddr2client[option->sId] = client;

  Info("AddClient success, id:{}", option->sId);
  return true;
}

bool xlinksClientMgr::DelClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);

  auto iter = m_mapAddr2client.find(option->sId);
  if (iter == m_mapAddr2client.end()) {
    Error("DelClient failed, client not found, id:{}", option->sId);
    return false;
  }

  iter->second->Stop();
  m_mapAddr2client.erase(iter);

  Info("DelClient success, id:{}", option->sId);
  return true;
}

std::shared_ptr<xlinksClient> xlinksClientMgr::GetClient(
    std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);

  auto iter = m_mapAddr2client.find(option->sId);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }

  return nullptr;
}

std::shared_ptr<xlinksClient> xlinksClientMgr::GetClient(
    const std::string& id) {
  std::lock_guard<std::mutex> lock(m_mutex);

  auto iter = m_mapAddr2client.find(id);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }

  return nullptr;
}

std::unordered_map<std::string, std::shared_ptr<xlinksClient>>&
xlinksClientMgr::GetAllClient() {
  return m_mapAddr2client;
}

void xlinksClientMgr::ClearClient() {
  std::lock_guard<std::mutex> lock(m_mutex);

  for (auto& pair : m_mapAddr2client) {
    pair.second->Stop();
  }

  m_mapAddr2client.clear();
  Info("ClearClient success");
}

}  // namespace xboard
}  // namespace xbrother

