#include "soap_message.h"

#include "third_party/xpack/thirdparty/rapidxml/rapidxml_print.hpp"

namespace xbrother {
namespace xboard {

SoapMessage::SoapMessage(std::string str) {
  XMLDocunemt doc;
  doc.parse<0>(&str.front());
  auto node = doc.first_node();
  if (!node) return;
  m_msgHeader = node->name();
  auto pk_type = node->first_node("PK_Type");
  if (!pk_type) return;
  if (auto pk_name = pk_type->first_node("Name")) {
    m_msgType.Name = std::string(pk_name->value(), pk_name->value_size());
  }
  if (auto pk_code = pk_type->first_node("Code")) {
    m_msgType.Code = std::string(pk_code->value(), pk_code->value_size());
  }
  auto info_node = node->last_node();
  if (!info_node) return;
  std::string formatXML;
  rapidxml::print(std::back_inserter(formatXML), doc, 0);
  m_userData = UserData(formatXML);
}

SoapMessage::SoapMessage(const PkType& msgType, UserData&& userData,
                         const std::string& msgHeader)
    : m_msgType(msgType), m_userData(userData), m_msgHeader(msgHeader) {}

std::string SoapMessage::ToString() const {
  return MessageDefine::XML_DEFINE + "<" + m_msgHeader + "><PK_Type><Name>" +
         m_msgType.Name + "</Name><Code>" + m_msgType.Code +
         "</Code></PK_Type>" + m_userData.Data() + "</" + m_msgHeader + ">";
}

}  // namespace xboard
}  // namespace xbrother
