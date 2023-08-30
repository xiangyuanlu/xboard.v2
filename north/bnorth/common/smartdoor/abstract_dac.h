
#pragma once
#include <string>

namespace xbrother {
namespace xboard {

class AbstractDac {
 public:
  virtual bool GetDacEvents(std::string& response) = 0;

 protected:
  std::string m_resourceID;
};

}  // namespace xboard
}  // namespace xbrother