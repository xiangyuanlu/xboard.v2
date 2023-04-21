

#include "soap_router.h"

#include "pkg/util/log/log.h"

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
void SoapRouter::HandleRequest(const std::string_view& req, std::string& res) {
  auto reqSoapMessage = m_messageProxy->Decode(req);

  auto pkType = reqSoapMessage.GetPkType();
  auto respHandlerIt = m_req2respHandler.find(pkType.Name);
  //如果没有相应的处理函数，直接忽略
  if (respHandlerIt == m_req2respHandler.end()) {
    Error("unregistered request Pk_Type Name: {}", pkType.Name);
    return;
  }
  const RespHandler& respHandler = respHandlerIt->second;
  auto reqParam = reqSoapMessage.GetUserData();
  SoapMessage respSoapMessage(respHandler.first,
                              std::move(respHandler.second(reqParam)),
                              MessageDefine::Response);
  res = m_messageProxy->Encode(respSoapMessage);
}

// AddRoute("LOGIN",{"LOGIN_ACK",101},RouteLoseFunc);

// UserData RouteLoseFunc(UserData& req) {
//   PkType user;
//   req.GetObject(user);

//   //业务********

//   return UserData(user, "Info");
// }

}  // namespace xboard
}  // namespace xbrother