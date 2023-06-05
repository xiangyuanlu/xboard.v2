#include "b_client_mgr.h"

namespace xbrother {
namespace xboard {

bool BClientMgr::UpdateClient(const std::string& id, const nlohmann::json& cfg) {
  auto clientIt = m_id2client.find(id);
  if (clientIt == m_id2client.end()) return false;
  return clientIt->second->UpdateOption(cfg);
}

//删除客户端。若该id为VIP客户端的id，重置VIP
void BClientMgr::DeleteClient(const std::string& id) {
  //页面接口,需要删除客户端
  std::lock_guard<std::mutex> lock(m_mtx);
  auto clientIt = m_id2client.find(id);
  if (clientIt == m_id2client.end()) return;
  clientIt->second->Release();
  m_id2client.erase(clientIt);
  if (id == m_vipID) {
    m_vipID = m_id2client.empty() ? "" : m_id2client.begin()->first;
  }
}

//获取客户端配置,返回是否有更新
bool BClientMgr::GetClientOption(const std::string& id, nlohmann::json& cfg) {
  std::lock_guard<std::mutex> lock(m_mtx);
  auto clientIt = m_id2client.find(id);
  if (clientIt == m_id2client.end()) return false;
  return clientIt->second->GetOption(cfg);
}

std::shared_ptr<BClient> BClientMgr::GetClient(const std::string& id) {
  std::lock_guard<std::mutex> lock(m_mtx);
  auto clientIt = m_id2client.find(id);
  return clientIt != m_id2client.end() ? clientIt->second : nullptr;
}

std::shared_ptr<BClient> BClientMgr::GetVIPClient() {
  std::lock_guard<std::mutex> lock(m_mtx);
  auto clientIt = m_id2client.find(m_vipID);
  return clientIt != m_id2client.end() ? clientIt->second : nullptr;
}

void BClientMgr::Clear() {
  //清空是系统行为,不删除目录
  std::lock_guard<std::mutex> lock(m_mtx);
  for (const auto& clientIt : m_id2client) {
    clientIt.second->Stop();
  }
  m_id2client.clear();
}

bool BClientMgr::Empty() {
  std::lock_guard<std::mutex> lock(m_mtx);
  return m_id2client.empty();
}

}  // namespace xboard
}  // namespace xbrother