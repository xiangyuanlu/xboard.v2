//从wsdl文件解析出soap消息模板
/*
通常的wsdl可能有多个portType，这将会解出多个报文模板，但B接口只有一个
为方便起见，视为一个wsdl文件只含一个portype，解出一个input和一个output
业务命名空间,使用tns而不是服务的缩写
*/
#pragma once
#include "delegate_namespace.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class WSDLhelper {
 public:
  friend class TemplateBuilder;

  // bool Parse(const std::string& strContent);

  bool ParseFile(const std::string& wsdlPath);

 private:
  bool GetMsgName(const char* operationType, std::string& result);
  bool GetMsgBody();
  bool GetMsgPart(const std::string& inputMsgName, const std::string& outputMsgName);

 private:
  DelegateNamespace m_wsdlNs;  //全局wsdl节点命名空间
  DelegateNamespace m_xmlNs;   // xml属性名命名空间

  std::string m_invokeName;                               // inoke及输入输出消息名称(invokeRequest)
  rapidxml::xml_node<>* m_definitions;                    // definitions节点(根节点)
  rapidxml::xml_node<>*m_inputBody, *m_outputBody;        // binding-input/output
  rapidxml::xml_node<>*m_inputMsgPart, *m_outputMsgPart;  // message-input/output

  rapidxml::xml_document<> m_doc;
};

}  // namespace xboard
}  // namespace xbrother