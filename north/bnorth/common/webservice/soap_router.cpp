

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

void SoapRouter::AddRawRoute(const std::string& reqName, const PkType& respType, RawHandleFunc func) {
  if (reqName.empty() || !func) return;
  m_rawReq2respHandler[reqName] = {respType, func};
}

/*路由分发
解码request----->过滤----->优先使用原始处理器获取response----->编码response
PS:一般情况下都有注册处理器
 */
bool SoapRouter::HandleRequest(cinatra::request& req, std::string& res) {
  auto reqBody = req.body();
  OpDebug("bnorth: SUServer receive message: {}\n", std::string(reqBody.data(), reqBody.size()));
  //解码request
  SoapMessage reqMessage;
  if (!m_messageProxy->Decode(reqBody, reqMessage)) return false;

  const PkType& reqPkType = reqMessage.GetPkType();
  PkType* respPkType = nullptr;
  std::shared_ptr<UserData> reqData = reqMessage.GetUserData();
  std::shared_ptr<UserData> respData = nullptr;
  //过滤
  if (m_messageFilter) respData = m_messageFilter(reqData);
  //选择处理器
  auto rawHandlerIt = m_rawReq2respHandler.find(reqPkType.Name);
  if (rawHandlerIt == m_rawReq2respHandler.end()) {
    auto handlerIt = m_req2respHandler.find(reqPkType.Name);
    if (handlerIt == m_req2respHandler.end()) {
      Error("bnorth: unregistered request Pk_Type Name: {}", reqPkType.Name);
      return false;
    }
    respPkType = &handlerIt->second.first;
    if (!respData) respData = handlerIt->second.second(reqData);
  } else {
    respPkType = &rawHandlerIt->second.first;
    if (!respData) respData = rawHandlerIt->second.second(req, reqData);
  }
  //编码response
  res = m_messageProxy->Encode(SoapMessage(*respPkType, respData), MessageDefine::Response);
  OpDebug("bnorth: SUServer send response message: {}\n", res);
  return true;
}

}  // namespace xboard
}  // namespace xbrother