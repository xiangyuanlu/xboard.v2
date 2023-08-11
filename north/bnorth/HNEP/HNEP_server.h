#pragma once
#include "webservice/soap_server.h"

namespace xbrother {
namespace xboard {

class HNEPContext;

class HNEPServer : public SoapServer {
 public:
  HNEPServer(int threadNum, const std::string& wsdlPath);

  void Init(HNEPContext* context);

  void Init(std::shared_ptr<SoapServerOption> serverOption) override;

  bool UpdateOption(const nlohmann::json& sourceJson);

  bool GetOption(nlohmann::json& result);

 protected:
  void InitRoute() override;

  void InitMessageProxy() override;

 private:
  std::shared_ptr<UserData> MessageFilter(const std::shared_ptr<UserData>& req);

  /**********************************添加业务接口函数**********************************/

  std::shared_ptr<UserData> GetData(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetPoint(const std::shared_ptr<UserData>& req);

  // std::shared_ptr<UserData> GetThreshold(const std::shared_ptr<UserData>& req);  //未使用SC未实现
  // std::shared_ptr<UserData> SetThreshold(const std::shared_ptr<UserData>& req);  //未使用

  std::shared_ptr<UserData> GetLogin(cinatra::request& rawRequest, const std::shared_ptr<UserData>& reqData);

  std::shared_ptr<UserData> GetFTP(const std::shared_ptr<UserData>& req);

  // std::shared_ptr<UserData> SetFTP(const std::shared_ptr<UserData>& req);//未使用

  std::shared_ptr<UserData> TimeCheck(const std::shared_ptr<UserData>& req);

  std::shared_ptr<UserData> GetSUInfo(const std::shared_ptr<UserData>& req);
  // std::shared_ptr<UserData> UpdateSUInterval(const std::shared_ptr<UserData>& req);  //未使用

  // std::shared_ptr<UserData> SetSUReboot(const std::shared_ptr<UserData>& req);  //未使用

  std::shared_ptr<UserData> GetDevConf(const std::shared_ptr<UserData>& req);
  std::shared_ptr<UserData> SetDevConfData(const std::shared_ptr<UserData>& req);

  // std::shared_ptr<UserData> GetStorageRule(const std::shared_ptr<UserData>& req);//未使用
  // std::shared_ptr<UserData> SetStorageRule(const std::shared_ptr<UserData>& req);  //未使用

 private:
  HNEPContext* m_context;
};
}  // namespace xboard
}  // namespace xbrother