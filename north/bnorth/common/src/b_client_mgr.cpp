#include "b_client_mgr.h"

#include "soap_template.h"

namespace xbrother {
namespace xboard {

BClientMgr::BClientMgr(const ClientConf& clientConf) : m_clientConf(clientConf) {
  m_inputTemplate = std::make_shared<SoapTemplate>();
  m_outputTemplate = std::make_shared<SoapTemplate>();
}

bool BClientMgr::UpdateOption(const std::string& inputTemp, const std::string& outputTemp) {
  return m_inputTemplate->Parse(inputTemp) && m_outputTemplate->Parse(outputTemp);
}

//删除客户端。若该id为VIP客户端的id，重置VIP
void BClientMgr::DeleteClient(const std::string& id) {
  std::lock_guard<std::mutex> lock(m_mtx);
  auto clientIt = m_id2client.find(id);
  if (clientIt == m_id2client.end()) return;
  clientIt->second->Stop();
  m_id2client.erase(clientIt);
  if (id == m_vipID) {
    m_vipID = m_id2client.empty() ? "" : m_id2client.begin()->first;
  }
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