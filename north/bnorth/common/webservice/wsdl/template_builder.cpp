//!!!rapidxml不会持有字符串内存,必须将字符串添加到内存池中或者手动保持一个更长的生命周期
#include "template_builder.h"

#include "soap_util.h"

using namespace std;

namespace xbrother {
namespace xboard {

bool TemplateBuilder::Build(const std::string& wsdlPath) {
  if (!m_helper.ParseFile(wsdlPath)) return false;
  Clear();
  if (!BuildEnvelope() || !BuildHeader() || !BuildBody()) return false;
  BuildCouple();
  return BuildMessagePart(m_inputDoc, m_inputNode, m_helper.m_inputBody, m_helper.m_inputMsgPart) &&
         BuildMessagePart(m_outputDoc, m_outputNode, m_helper.m_outputBody, m_helper.m_outputMsgPart);
}

void TemplateBuilder::Clear() {
  m_inputDoc.clear();
  m_outputDoc.clear();
  m_inputNode = nullptr;
  m_outputNode = nullptr;
}

//创建soapenv:Envelope节点,填充soapenv,xsd,xsi,tns,soapenc属性
bool TemplateBuilder::BuildEnvelope() {
  m_inputNode = m_inputDoc.allocate_node(rapidxml::node_element, "soapenv:Envelope");
  m_inputDoc.append_node(m_inputNode);
  const auto& xmlNs = m_helper.m_xmlNs;

  // soapenv
  m_inputNode->append_attribute(
      m_inputDoc.allocate_attribute(m_inputDoc.allocate_string(xmlNs.FullName("soapenv").c_str()),
                                    m_inputDoc.allocate_string("http://schemas.xmlsoap.org/soap/envelope/")));
  // xsd和xsi
  string xsdName = xmlNs.FullName("xsd");
  auto xsdAttr = m_helper.m_definitions->first_attribute(xsdName.c_str());
  string xsdValue, xsiValue;
  if (xsdAttr) {
    xsdValue = xsdAttr->value();
    xsiValue = xsdAttr->value() + string("-instance");
  } else {
    xsdValue = "http://www.w3.org/2001/XMLSchema";
    xsiValue = "http://www.w3.org/2001/XMLSchema-instance";
  }
  m_inputNode->append_attribute(m_inputDoc.allocate_attribute(m_inputDoc.allocate_string(xsdName.c_str()),
                                                              m_inputDoc.allocate_string(xsdValue.c_str())));
  m_inputNode->append_attribute(m_inputDoc.allocate_attribute(m_inputDoc.allocate_string(xmlNs.FullName("xsi").c_str()),
                                                              m_inputDoc.allocate_string(xsiValue.c_str())));

  // tns
  //优先找targetNamespace,再找impl,再找tns
  auto tnsAttr = m_helper.m_definitions->first_attribute("targetNamespace");
  if (!tnsAttr) {
    tnsAttr = m_helper.m_definitions->first_attribute(xmlNs.FullName("impl").c_str());
    if (!tnsAttr) {
      tnsAttr = m_helper.m_definitions->first_attribute(xmlNs.FullName("tns").c_str());
      if (!tnsAttr) return false;
    }
  }
  m_inputNode->append_attribute(m_inputDoc.allocate_attribute(m_inputDoc.allocate_string(xmlNs.FullName("tns").c_str()),
                                                              m_inputDoc.allocate_string(tnsAttr->value())));
  // soapenc
  auto encAttr = m_helper.m_definitions->first_attribute(xmlNs.FullName("soapenc").c_str());
  if (!encAttr) {
    encAttr = m_helper.m_definitions->first_attribute(xmlNs.FullName("enc").c_str());
    //再没有就算了
    if (!encAttr) return true;
  }
  m_inputNode->append_attribute(m_inputDoc.allocate_attribute(m_inputDoc.allocate_string(encAttr->name()),
                                                              m_inputDoc.allocate_string(encAttr->value())));
  return true;
}

//创建soapenv:Header节点
bool TemplateBuilder::BuildHeader() {
  auto node = m_inputDoc.allocate_node(rapidxml::node_element, "soapenv:Header");
  m_inputNode->append_node(node);
  return true;
}

//创建soapenv:Body节点
bool TemplateBuilder::BuildBody() {
  auto node = m_inputDoc.allocate_node(rapidxml::node_element, "soapenv:Body");
  m_inputNode->append_node(node);
  m_inputNode = node;
  return true;
}

//将已创建的input节点复制到output
void TemplateBuilder::BuildCouple() {
  m_inputDoc.clone_node(m_inputDoc.first_node(), &m_outputDoc);
  auto node = m_outputDoc.first_node();
  //查找到最深的节点，复制指针
  m_outputNode = GetDeepestNode(node);
}

//创建input和output中有差异的节点,body和xmlData/InovkeReturn节点
bool TemplateBuilder::BuildMessagePart(rapidxml::xml_document<>& doc, rapidxml::xml_node<char>* targetNode,
                                       rapidxml::xml_node<char>* bindingBody, rapidxml::xml_node<char>* msgPart) {
  // 1从portType-operation节点中找到input和output消息,
  // 2从binding-input/output填入相应的属性
  // 3从message-input/output填入相应的属性
  auto encodingStyle = bindingBody->first_attribute("encodingStyle");
  auto encodingStyleName = doc.allocate_string("soapenv:encodingStyle");
  if (encodingStyle) {
    targetNode->append_attribute(
        doc.allocate_attribute(encodingStyleName, doc.allocate_string(encodingStyle->value())));
  } else {
    targetNode->append_attribute(
        doc.allocate_attribute(encodingStyleName, doc.allocate_string("http://schemas.xmlsoap.org/soap/encoding/")));
  }
  auto invokeName = "tns:" + m_helper.m_invokeName;
  auto node = doc.allocate_node(rapidxml::node_element, doc.allocate_string(invokeName.c_str()));
  targetNode->append_node(node);
  targetNode = node;
  auto msgName = msgPart->first_attribute("name");
  if (!msgName) return false;
  node = doc.allocate_node(rapidxml::node_element, doc.allocate_string(msgName->value()));
  targetNode->append_node(node);
  targetNode = node;
  auto typeValue = msgPart->first_attribute("type");
  if (typeValue) {
    targetNode->append_attribute(
        doc.allocate_attribute(doc.allocate_string("xsi:type"), doc.allocate_string(typeValue->value())));
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother
