/*
负责协助构建一组模板
 */

#pragma once

#include "wsdl_helper.h"

namespace xbrother {
namespace xboard {

//一对输入输出soap报文模板

class ITemplatebuilder {
 public:
  virtual bool Build(const std::string& wsdlPath) = 0;
  virtual const rapidxml::xml_document<>& GetInputTemplate() = 0;
  virtual const rapidxml::xml_document<>& GetOutputTemplate() = 0;
};

//负责创建soap报文模板的各个节点
class TemplateBuilder : ITemplatebuilder {
 public:
  bool Build(const std::string& wsdlPath);
  const rapidxml::xml_document<>& GetInputTemplate() { return m_inputDoc; }
  const rapidxml::xml_document<>& GetOutputTemplate() { return m_outputDoc; }

 private:
  void Clear();
  bool BuildEnvelope();
  // bool BuildHeader();
  bool BuildBody();
  void BuildCouple();
  bool BuildMessagePart(rapidxml::xml_document<>& doc, rapidxml::xml_node<char>* targetNode,
                        rapidxml::xml_node<char>* bindingBody, rapidxml::xml_node<char>* msgPart);

 private:
  WSDLhelper m_helper;
  rapidxml::xml_document<> m_inputDoc, m_outputDoc;  //请求和回复报文
  rapidxml::xml_node<>*m_inputNode, *m_outputNode;   //请求和回复报文的节点
};

}  // namespace xboard
}  // namespace xbrother