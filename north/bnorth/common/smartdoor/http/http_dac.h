/*
HTTP客户端逻辑：
客户端应周期性（如5秒/次）地调用此接口用来获取实时刷卡记录和实时告警记录。
1.客户端启动运行后，第1次调用时record_index和alarm_index赋值0。
2.第二次以后，record_index赋值为record_last_get值；alarm_index赋值为alarm_last_get值。
HTTP服务端逻辑：
1.当record_index等于0时，更新record_last_get值为系统最后一条刷卡记录+1，record字段为空数组。
   当record_index＞0时，返回大于等于record_index的刷卡记录，并更新record_last_get值。如无新的刷卡记录，则record字段为空数组。
   当record_last_get值大于100000（10万）时，更新record_last为1。
2..当alarm_index等于0时，更新alarm_last_get值为系统最后一条告警记录+1，alarm字段为空数组。
   当alarm_index＞0时，返回大于等于alarm_index的刷卡记录，并更新alarm_last_get值。如无新的刷卡记录，则alarm字段为空数组。
   当alarm_last_get值大于100000（10万）时，更新alarm_last为1。
3.服务端最多返回最近【1分钟】的刷卡记录或告警记录。
*/

#pragma once

#include <functional>

#include "http_dac_define.h"
#include "smartdoor/abstract_dac.h"

namespace xbrother {
namespace xboard {

class HttpDac : public AbstractDac {
 public:
  HttpDac(const std::string& resourceID, const std::function<int(const AdvanceInfo&, std::string&)>& callFunc,
          const std::string& url = DacRequestURL::GET_EVENT);

  bool GetDacEvents(AdvanceInfo& response) override;

 private:
  std::function<int(const AdvanceInfo&, std::string&)> m_func;
  AdvanceInfo m_eventReqInfo;  //南向接口请求参数
  EventIndex m_currIndex;      //当前已获取到的事件和告警索引
};

}  // namespace xboard
}  // namespace xbrother