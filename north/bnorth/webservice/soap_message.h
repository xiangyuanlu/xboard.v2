#pragma once
#include "soap_define.h"

namespace xbrother {
namespace xboard {

class SoapMessage {
 public:
  SoapMessage(std::string str);

  SoapMessage(const PkType& msgType, UserData&& userData,
              const std::string& msgHeader = MessageDefine::Request);

  inline const PkType GetPkType() { return m_msgType; }

  inline const UserData& GetUserData() { return m_userData; }

  std::string ToString() const;

 private:
  PkType m_msgType;
  UserData m_userData;
  std::string m_msgHeader;
};

}  // namespace xboard
}  // namespace xbrother