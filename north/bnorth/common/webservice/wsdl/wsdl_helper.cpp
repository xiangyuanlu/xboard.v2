#include "wsdl_helper.h"

namespace xbrother {
namespace xboard {

bool WSDLhelper::ParseFile(const std::string& wsdlPath) {
  rapidxml::file<> wsdlFile(wsdlPath.c_str());
  try {
    m_doc.parse<0>(wsdlFile.data());
  } catch (...) {
    return false;
  }
  m_definitions = m_doc.first_node();
  if (!m_definitions) return false;
  // wsdl命名空间 "wsdl:"
  m_wsdlNs.LoadNsFromStr(m_definitions->name());
  //加载"xmlns:"
  auto attr = m_definitions->first_attribute();
  if (!attr) return false;
  do {
    if (m_xmlNs.LoadNsFromStr(attr->name())) break;
    attr = attr->next_attribute();
  } while (attr);

  std::string inputMsgName, outputMsgName;
  if (!GetMsgName(m_wsdlNs.FullName("input").c_str(), inputMsgName) ||
      !GetMsgName(m_wsdlNs.FullName("output").c_str(), outputMsgName)) {
    return false;
  }
  return GetMsgBody() && GetMsgPart(inputMsgName, outputMsgName);
}

//从portType节点中找到消息名
bool WSDLhelper::GetMsgName(const char* operationType, std::string& result) {
  auto portType = m_definitions->first_node(m_wsdlNs.FullName("portType").c_str());
  if (!portType) return false;
  auto portTypeOperation = portType->first_node(m_wsdlNs.FullName("operation").c_str());
  if (!portTypeOperation) return false;
  auto invokeAttr = portTypeOperation->first_attribute("name");
  if (!invokeAttr) return false;
  m_invokeName = invokeAttr->value();

  auto msgNode = portTypeOperation->first_node(operationType);
  if (!msgNode) return false;
  auto msgNameAttr = msgNode->first_attribute("name");
  if (!msgNameAttr) return false;
  result = msgNameAttr->value();
  return true;
}

bool WSDLhelper::GetMsgBody() {
  auto bindingNode = m_definitions->first_node(m_wsdlNs.FullName("binding").c_str());
  if (!bindingNode) return false;
  auto operationNode = bindingNode->first_node(m_wsdlNs.FullName("operation").c_str());
  if (!operationNode) return false;
  auto inputNode = operationNode->first_node(m_wsdlNs.FullName("input").c_str());
  auto outputNode = operationNode->first_node(m_wsdlNs.FullName("output").c_str());
  if (!inputNode || !outputNode) return false;
  m_inputBody = inputNode->first_node();
  m_outputBody = outputNode->first_node();
  if (!m_inputBody || !m_outputBody) return false;
  return true;
}

bool WSDLhelper::GetMsgPart(const std::string& inputMsgName, const std::string& outputMsgName) {
  auto messageNode = m_definitions->first_node(m_wsdlNs.FullName("message").c_str());
  if (!messageNode) return false;
  do {
    auto messagePart = messageNode->first_node();
    auto nameAttr = messageNode->first_attribute("name");
    if (!nameAttr) return false;
    std::string msgName = nameAttr->value();
    if (msgName == inputMsgName) {
      m_inputMsgPart = messagePart;
    } else if (msgName == outputMsgName) {
      m_outputMsgPart = messagePart;
    }
    messageNode = messageNode->next_sibling(m_wsdlNs.FullName("message").c_str());
  } while (messageNode);
  return true;
}

}  // namespace xboard
}  // namespace xbrother