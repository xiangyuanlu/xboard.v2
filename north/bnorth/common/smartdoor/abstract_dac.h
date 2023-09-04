
#pragma once
#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

struct AdvanceInfo {
  std::string resourceID;
  std::string url;
  std::string body;  //参数体
  XPACK(O(url), A(resourceID, "param json:param", body, "requestBody json:requestBody"));
};

class AbstractDac {
 public:
  virtual bool GetDacEvents(AdvanceInfo& response) = 0;

 protected:
  std::string m_resourceID;
};

}  // namespace xboard
}  // namespace xbrother