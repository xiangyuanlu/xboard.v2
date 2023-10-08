#include "http_dac.h"

#include <nlohmann/json.hpp>

#include "smartdoor/dac_mgr.h"
#include "third_party/xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {

HttpDac::HttpDac(const std::string& resourceID, const std::function<int(const AdvanceInfo&, std::string&)>& callFunc,
                 const std::string& url)
    : m_func(callFunc) {
  m_eventReqInfo.resourceID = resourceID;
  m_eventReqInfo.url = url;
  m_currIndex.alarm_index = 0;
  m_currIndex.record_index = 0;
}

bool HttpDac::GetDacEvents(AdvanceInfo& response) {
  m_eventReqInfo.body = xpack102::json::encode(m_currIndex);
  std::string resp;
  // 0:SUCCESS_X
  if (0 != m_func(m_eventReqInfo, resp)) return false;
  try {
    nlohmann::json httpRespJson = nlohmann::json::parse(resp);
    auto& dataJson = httpRespJson["data"];
    if (!dataJson.is_object() || dataJson.empty()) return false;
    m_currIndex.alarm_index = dataJson["alarm_last_get"];
    m_currIndex.record_index = dataJson["record_last_get"];
    auto& recordJson = dataJson["record"];
    auto& alarmJson = dataJson["alarm"];
    //没有新的告警或事件，返回false
    if (recordJson.empty() && alarmJson.empty()) return false;
  } catch (...) {
    return false;
  }

  response.resourceID = m_eventReqInfo.resourceID;
  response.url = m_eventReqInfo.url;
  response.body = resp;

  return true;
}

}  // namespace xboard
}  // namespace xbrother