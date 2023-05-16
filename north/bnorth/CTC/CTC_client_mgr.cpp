#include "CTC_client_mgr.h"

namespace xbrother {
namespace xboard {

//添加一个客户端。如果是第一个客户端，置为VIP客户端
bool CTCClientMgr::AddClient(const std::string& id, const nlohmann::json& cfg) {
  CTCRegisterConf registerConf;
  if (!GetRegisterConf(cfg, registerConf)) return false;
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_unique<SafetyStringConverter>(m_inputTemplate, registerConf.password),
      std::make_unique<SafetySoapMessageConverter>(m_outputTemplate, registerConf.password));
  auto client = std::make_shared<CTCClient>(messageProxy, m_clientConf, std::move(registerConf));
  if (m_id2client.empty()) m_vipID = id;
  if (!m_id2client.emplace(id, client).second) return false;
  client->Start();
  return true;
}

bool CTCClientMgr::UpdateClient(const std::string& id, const nlohmann::json& cfg) { return true; }

bool CTCClientMgr::GetRegisterConf(const nlohmann::json& cfg, CTCRegisterConf& registerConf) {
  try {
    registerConf.name = cfg["registerName"];
    registerConf.password = cfg["registerPassword"];
    registerConf.SCAddress =
        std::string(cfg["registerIP"]) + std::string(cfg["registerPort"]) + std::string(cfg["SC_address"]);
  } catch (...) {
    return false;
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother