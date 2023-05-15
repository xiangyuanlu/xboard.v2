#pragma once
#include "CTC_client.h"
#include "src/b_client_mgr.h"

namespace xbrother {
namespace xboard {
class CTCClientMgr : public BClientMgr {
 public:
  CTCClientMgr(const ClientConf& clientConf) : BClientMgr(clientConf) {}

  bool AddClient(const std::string& id, const nlohmann::json& cfg);

  bool UpdateClient(const std::string& id, const nlohmann::json& cfg);

 private:
  bool GetRegisterConf(const nlohmann::json& cfg, CTCRegisterConf& registerConf);
};

}  // namespace xboard
}  // namespace xbrother
