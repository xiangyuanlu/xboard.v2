#pragma once
#include "webservice/soap_server.h"

namespace xbrother {
namespace xboard {

class CTCCContext;

class CTCCServer : public SoapServer {
 public:
  CTCCServer(int threadNum, const std::string& wsdlPath);

  void Init(CTCCContext* context);

  bool UpdateOption(const nlohmann::json& sourceJson);

  bool GetOption(nlohmann::json& result);

 protected:
  void InitRoute() override;

  void InitMessageProxy() override;

 private:
  std::string GetWhiteListString();

  std::shared_ptr<UserData> MessageFilter(const std::shared_ptr<UserData>& req);

  /**********************************添加业务接口函数**********************************/

  std::shared_ptr<UserData> SetSCIP(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSchemeConfig(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetSchemeConfig(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetFactoryConfig(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetFactoryConfig(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSPConfigOption(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetSPConfigOption(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetData(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> AskTodayHistory(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetActiveAlarm(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> SetRMCtrlCmd(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSUFtp(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetSUFtp(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> SetTime(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSUInfo(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> SetSUReboot(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSOResInfo(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSmartDoor(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> SetSmartDoor(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSmartDoorUser(const std::shared_ptr<UserData>& req);

  void GetSOInfoTest();

  void GetSmartDoorUserTest();

 private:
  CTCCContext* m_context;
};
}  // namespace xboard
}  // namespace xbrother