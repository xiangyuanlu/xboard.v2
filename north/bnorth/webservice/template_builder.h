/*
负责协助构建单个模板
 */

#pragma once

#include "soap_define.h"
#include "soap_template.h"
#include "wsdl_helper.h"

namespace xbrother {
namespace xboard {

//一对输入输出soap报文模板
using PingpongTemplate = std::pair<SoapTemplate, SoapTemplate>;

class ITemplatebuilder {
 public:
  virtual bool Build(const std::string& operName) = 0;
  virtual bool GetTemplate(PingpongTemplate& templates) = 0;
};

//负责创建soap报文模板的各个节点
class TemplateBuilder : ITemplatebuilder {
 public:
  TemplateBuilder(const std::string& wsdlPath);

  bool Build(const std::string& operName);
  bool GetTemplate(PingpongTemplate& templates);

 private:
  bool BuildEnvelope();
  bool BuildHeader();
  bool BuildBody();
  void CopyChildren();
  bool BuildMessagePart();

 private:
  WSDLhelper m_helper;
  std::atomic<bool> m_success;
  XMLDocunemt m_inputDoc, m_outputDoc;              //请求和回复报文
  rapidxml::xml_node<>*m_inputNode, *m_outputNode;  //请求和回复报文的节点
};

}  // namespace xboard
}  // namespace xbrother