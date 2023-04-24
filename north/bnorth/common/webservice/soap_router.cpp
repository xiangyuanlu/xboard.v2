

#include "soap_router.h"

#include "pkg/util/log/log.h"
#include "soap_define.h"
#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

/**
 * @brief 添加路由，原则上一旦开始处理请求就不允许添加新的路由
 *
 * @param reqName 请求的PK_Type中的Name
 * @param respType 应答的PK_Type
 * @param func 响应处理函数
 */
void SoapRouter::AddRoute(const std::string& reqName, const PkType& respType,
                          HandleFunc func) {
  if (reqName.empty() || !func) return;
  m_req2respHandler[reqName] = {respType, func};
}

//路由分发
bool SoapRouter::HandleRequest(const std::string_view& req, std::string& res) {
  auto reqSoapMessage = m_messageProxy->Decode(req);

  auto pkType = reqSoapMessage.GetPkType();
  auto respHandlerIt = m_req2respHandler.find(pkType.Name);
  //如果没有相应的处理函数
  if (respHandlerIt == m_req2respHandler.end()) {
    Error("unregistered request Pk_Type Name: {}", pkType.Name);
    return false;
  }
  const RespHandler& respHandler = respHandlerIt->second;
  auto respUserData = respHandler.second(reqSoapMessage.GetUserData());
  // respUserData可以是nullptr，代表无无返回参数
  SoapMessage respSoapMessage(respHandler.first, respUserData,
                              MessageDefine::Response);
  res = m_messageProxy->Encode(respSoapMessage);
  return true;
}

// AddRoute("LOGIN",{"LOGIN_ACK",101},TestFunc);

// std::shared_ptr<UserData> TestFunc(const std::shared_ptr<UserData>& req) {
//   PkType user;
//   req->GetObject(user);

//   //业务********

//   return std::make_shared<UserData>(user, "Info");
// }

}  // namespace xboard
}  // namespace xbrother