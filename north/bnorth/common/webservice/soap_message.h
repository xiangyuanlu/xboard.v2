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
  SoapMessage() = default;
  SoapMessage(std::string str) { Load(str); }
  SoapMessage(const PkType& msgType, const std::shared_ptr<UserData>& userData)
      : m_msgType(msgType), m_userData(userData) {}

  bool Load(std::string str);

  inline const PkType& GetPkType() const { return m_msgType; }

  inline std::shared_ptr<UserData>& GetUserData() { return m_userData; }

  std::string ToString() const;

 protected:
  PkType m_msgType;
  std::shared_ptr<UserData> m_userData;
};

}  // namespace xboard
}  // namespace xbrother