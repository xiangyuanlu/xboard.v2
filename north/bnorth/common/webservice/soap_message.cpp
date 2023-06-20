#include "soap_message.h"

#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"

namespace xbrother {
namespace xboard {

// PK_Type和Info两个节点
bool SoapMessage::Load(std::string str) {
  auto NamePos = str.find("Name");
  if (NamePos == std::string::npos) return false;
  NamePos += 5;
  auto NameEndPos = str.find("</Name", NamePos);
  if (NameEndPos == std::string::npos) return false;
  m_msgType.Name = str.substr(NamePos, NameEndPos - NamePos);

  auto CodePos = str.find("Code", NameEndPos);
  if (CodePos != std::string::npos) {
    //有Code
    CodePos += 5;
    auto CodeEndPos = str.find("</Code", CodePos);
    if (CodeEndPos != std::string::npos) m_msgType.Code = str.substr(CodePos, CodeEndPos - CodePos);
  }

  auto InfoPos = str.find("<Info", NameEndPos);
  auto InfoEndPos = str.rfind("</Info");
  if (InfoPos == std::string::npos || InfoEndPos == std::string::npos) return false;
  auto userData = str.substr(InfoPos, InfoEndPos - InfoPos + 7);
  //使用默认构造，避免调用模板方法
  m_userData = std::make_shared<UserData>();
  m_userData->SetSerialData(std::move(userData));
  return true;
}

//转化为xml格式，只有PK_Type和Userdata两个节点，无头节点
std::string SoapMessage::ToString() const {
  const std::string& paramData = m_userData ? m_userData->Data() : "";
  return "<PK_Type><Name>" + m_msgType.Name + "</Name><Code>" + m_msgType.Code + "</Code></PK_Type>" + paramData;
}

}  // namespace xboard
}  // namespace xbrother
