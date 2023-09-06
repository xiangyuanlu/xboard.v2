
#pragma once
#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

struct AdvanceInfo {
  std::string resourceID;
  std::string url;
  std::string body;  //参数体
  // std::string extend;  //额外信息，不在南向接口中传递
  XPACK(O(url), A(resourceID, "param json:param", body, "requestBody json:requestBody"));
};

class AbstractDac {
 public:
  //采集一次最新门禁告警、事件，返回true时发布事件
  virtual bool GetDacEvents(AdvanceInfo& response) = 0;
};

}  // namespace xboard
}  // namespace xbrother