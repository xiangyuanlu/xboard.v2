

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
void SoapRouter::AddRoute(const std::string& reqName, const PkType& respType, HandleFunc func) {
  if (reqName.empty() || !func) return;
  m_req2respHandler[reqName] = {respType, func};
}

//路由分发
bool SoapRouter::HandleRequest(const std::string_view& req, std::string& res) {
  OpDebug("bnorth: SUServer receive message: {}\n", std::string(req.data(), req.size()));
  SoapMessage reqMessage;
  if (!m_messageProxy->Decode(req, reqMessage)) return false;

  auto pkType = reqMessage.GetPkType();
  auto respHandlerIt = m_req2respHandler.find(pkType.Name);
  //如果没有相应的处理函数
  if (respHandlerIt == m_req2respHandler.end()) {
    Error("bnorth: unregistered request Pk_Type Name: {}", pkType.Name);
    return false;
  }
  const auto& respPkType = respHandlerIt->second.first;
  //尝试过滤
  auto userDataPtr = reqMessage.GetUserData();
  if (m_messageFilter) {
    auto filteredRes = m_messageFilter(userDataPtr);
    if (filteredRes) {
      SoapMessage respMessage(respPkType, filteredRes);
      res = m_messageProxy->Encode(respMessage, MessageDefine::Response);
      return true;
    }
  }
  //分发
  const auto& handleFunc = respHandlerIt->second.second;
  auto respUserData = handleFunc(userDataPtr);
  // respUserData可以是nullptr，代表无无返回参数
  SoapMessage respMessage(respPkType, respUserData);
  res = m_messageProxy->Encode(respMessage, MessageDefine::Response);
  OpDebug("bnorth: SUServer send response message: {}\n", res);
  return true;
}

}  // namespace xboard
}  // namespace xbrother