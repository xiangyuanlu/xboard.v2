#include "CTC_client.h"

#include "CTC_message.h"

namespace xbrother {
namespace xboard {

// CTCRegisterConf来源为页面配置option
CTCClient::CTCClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, const ClientConf& clientConf,
                     CTCRegisterConf&& registerConf)
    : BClient(messageProxy, clientConf), m_registerConf(std::move(registerConf)) {}

void CTCClient::UpdateOption(const nlohmann::json& cfg) {}

void CTCClient::Start() {}

void CTCClient::Stop() { m_runVar.notify_all(); }

void CTCClient::Run() {
  if (!Login()) {
    m_clientState = BClientState::Destroyed;
    return;
  }
  m_clientState = BClientState::Serving;
  //其他持续业务
}

bool CTCClient::Login() {
  m_clientState = BClientState::Registering;
  const auto& soapClient = m_clientFactory.GetClient();
  LoginInfo loginInfo;
  loginInfo.PassWord = m_registerConf.password;
  // TODO获取全局信息
  loginInfo.SUPort = 8080;

  SoapMessage req({"Login", "101"}, std::make_shared<UserData>(loginInfo));
  while (m_runFlag) {
    SoapResponse resp;
    if (soapClient->SendRequest(m_registerConf.SCAddress, req, resp)) {
      //注册成功，结束
      LoginACKInfo ackInfo;
      resp.userData->GetObject(ackInfo);
      m_SCConf.SCAddress = ackInfo.SCIP + ":" + std::to_string(ackInfo.SCPort) + "/service/SCService";

      return true;
    }
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(60));
    //提前被唤醒，将直接退出
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother
