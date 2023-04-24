#pragma once

#include <memory>

#include "user_data.h"

namespace xbrother {
namespace xboard {

//报文类型
struct PkType {
  std::string Name;  //类型名
  std::string Code;  //类型码，可能没有
};

class SoapMessage {
 public:
  SoapMessage(std::string str);

  SoapMessage(const PkType& msgType, const std::shared_ptr<UserData>& userData,
              const std::string& msgHeader);

  inline const PkType& GetPkType() { return m_msgType; }

  inline std::shared_ptr<UserData>& GetUserData() { return m_userData; }

  std::string ToString() const;

 private:
  PkType m_msgType;
  std::shared_ptr<UserData> m_userData;
  std::string m_msgHeader;
};

}  // namespace xboard
}  // namespace xbrother