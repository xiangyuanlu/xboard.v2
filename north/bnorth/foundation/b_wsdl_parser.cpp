#include "b_wsdl_parser.h"

#include <algorithm>
namespace xbrother {
namespace xboard {

using namespace std;
using namespace tinyxml2;

//从wsdl文件解析收发报文的模板，模板在外面清空，返回模板的层级，小于0表示报错
int BWSDLparser::CreateTemplate(XMLDocument& wsdlDoc, XMLDocument& reqTemp,
                                XMLDocument& respTemp) {
  // 0-获取wsdl相关节点*******************
  //第一个节点即definitions节点
  defineElement = wsdlDoc.FirstChildElement();
  wsdlNs.LoadNsFromStr(defineElement->Name());  // wsdl命名空间
  auto wsdlAttr = defineElement->FirstAttribute();
  while (wsdlAttr) {
    if (xmlNs.LoadNsFromStr(wsdlAttr->Name())) break;  // xmlns命名空间
    wsdlAttr = wsdlAttr->Next();
  }
  // portType
  auto portTypeElement =
      defineElement->FirstChildElement(wsdlNs.FullName("portType").c_str());
  //命名空间名称使用缩写，例如FSUService->fsus
  string sName = wsdlUtil::GetAbbrNameBySuffix(
      portTypeElement->Attribute("name"), "ervice");
  // portType下的operation，定义消息体节点名
  auto portTypeOperation =
      portTypeElement->FirstChildElement(wsdlNs.FullName("operation").c_str());
  // portType下的输入，定义发送报文内容
  auto portTypeInput =
      portTypeOperation->FirstChildElement(wsdlNs.FullName("input").c_str());
  // portType下的输出，定义返回报文内容
  auto portTypeOutput =
      portTypeOperation->FirstChildElement(wsdlNs.FullName("output").c_str());
  // binding下的operation，定义消息体属性
  auto bindingOperation =
      defineElement->FirstChildElement(wsdlNs.FullName("binding").c_str())
          ->FirstChildElement(wsdlNs.FullName("operation").c_str());
  // message节点，定义消息体内容
  auto msgElement =
      defineElement->FirstChildElement(wsdlNs.FullName("message").c_str());

  // 1-创建soap模板相关节点*******************
  //全局soap模板命名空间
  auto envNode = reqTemp.NewElement("soapenv:Envelope");
  reqTemp.InsertFirstChild(envNode);

  DefineEnvelope(envNode, sName);
  // invoke节点
  auto invokeName = portTypeOperation->Attribute("name");
  auto reqInvoke = CreateCommonBody(envNode, invokeName);
  // 2-以下报文内容，request和response可能不一样
  reqTemp.DeepCopy(&respTemp);
  int nodeDepth = 1;
  auto respInvoke = respTemp.FirstChildElement();
  while (respInvoke && !respInvoke->NoChildren()) {
    nodeDepth++;
    respInvoke = respInvoke->LastChildElement();
  }

  //填充request和response的data节点属性
  while (bindingOperation) {
    //其实就一个operation
    if (strcmp(bindingOperation->Attribute("name"), invokeName) == 0) {
      break;
    }
    bindingOperation = bindingOperation->NextSiblingElement();
  }
  if (!bindingOperation) return -1;
  //设置Request invoke属性
  DefineInvoke(reqInvoke, bindingOperation, wsdlNs.FullName("input").c_str());
  //设置Response invoke属性
  DefineInvoke(respInvoke, bindingOperation, wsdlNs.FullName("output").c_str());

  // xmldata节点
  auto reqMsgName = portTypeInput->Attribute("message");
  auto respMsgName = portTypeOutput->Attribute("message");
  DelegateNamespace msgNs;
  msgNs.LoadNsFromStr(reqMsgName);
  //创建request和response的data节点
  XMLElement *reqDataElement = nullptr, *respDataElement = nullptr;
  while (msgElement) {
    //其实就一个输入msg，一个输出msg
    if (strcmp(msgNs.PartName(reqMsgName).c_str(),
               msgElement->Attribute("name")) == 0) {
      reqDataElement = CreateDataBody(msgElement, reqInvoke);
      reqDataElement->InsertNewChildElement("Request");
    }
    if (strcmp(msgNs.PartName(respMsgName).c_str(),
               msgElement->Attribute("name")) == 0) {
      respDataElement = CreateDataBody(msgElement, respInvoke);
      respDataElement->InsertNewChildElement("Response");
    }
    msgElement = msgElement->NextSiblingElement();
  }
  if (!reqDataElement || !respDataElement) return -1;
  //公共3节点+私有2节点
  return nodeDepth + 2;
}

/**
 * @brief 解析wsdl的definitions节点，设置模板Envelope节点属性
 *
 * @param envNode 模板的Envelope节点
 * @param sName 业务名缩写或者tns,找不到targetNamespace时才尝试设置为tns
 */
void BWSDLparser::DefineEnvelope(XMLElement* envNode, string& sName) {
  // xsd
  auto wsdlAttr = defineElement->FindAttribute(xmlNs.FullName("xsd").c_str());
  // xsi
  string xsiValue;
  if (wsdlAttr) {
    envNode->SetAttribute(wsdlAttr->Name(), wsdlAttr->Value());
    xsiValue = wsdlAttr->Value() + string("-instance");
  } else {
    envNode->SetAttribute(xmlNs.FullName("xsd").c_str(),
                          "http://www.w3.org/2001/XMLSchema");
    xsiValue = "http://www.w3.org/2001/XMLSchema-instance";
  }
  envNode->SetAttribute(xmlNs.FullName("xsi").c_str(), xsiValue.c_str());
  // soapenv
  envNode->SetAttribute(xmlNs.FullName("soapenv").c_str(),
                        "http://schemas.xmlsoap.org/soap/envelope/");
  //业务命名空间
  wsdlAttr = defineElement->FindAttribute("targetNamespace");
  if (wsdlAttr) {
    envNode->SetAttribute(xmlNs.FullName(sName.c_str()).c_str(),
                          wsdlAttr->Value());
    businessNs.SetNamespace(sName + ':');
  } else {
    //尝试查找tns
    wsdlAttr = defineElement->FindAttribute(xmlNs.FullName("tns").c_str());
    if (wsdlAttr) {
      envNode->SetAttribute(xmlNs.FullName("tns").c_str(), wsdlAttr->Value());
      sName = "tns";
      businessNs.SetNamespace("tns:");
    }
  }
}

//添加公共节点：Header、body和业务invoke，返回invoke节点指针
XMLElement* BWSDLparser::CreateCommonBody(XMLElement* envNode,
                                          const char* operationName) {
  envNode->InsertNewChildElement("soapenv:Header");
  auto bodyNode = envNode->InsertNewChildElement("soapenv:Body");
  return bodyNode->InsertNewChildElement(
      businessNs.FullName(operationName).c_str());
}

/**
 * @brief 定义Invoke节点属性
 *
 * @param invokeNode Invoke节点指针
 * @param bindingBodyElement binding 对应invoke的operation节点，定义了节点属性
 */
void BWSDLparser::DefineInvoke(tinyxml2::XMLElement* invokeNode,
                               tinyxml2::XMLElement* bindingOperation,
                               const char* operationName) {
  //只添加encodingStyle属性
  auto encodingStyleValue = bindingOperation->FirstChildElement(operationName)
                                ->FirstChildElement()
                                ->Attribute("encodingStyle");
  if (encodingStyleValue) {
    invokeNode->SetAttribute("soapenv:encodingStyle", encodingStyleValue);
  }
}

/**
 * @brief 根据wsdl消息节点创建data节点，如xmlData、invokeReturn
 *
 * @param msgElement wsdl消息节点
 * @param invokeNode 模板的invoke节点
 * @return XMLElement* data节点指针
 */
XMLElement* BWSDLparser::CreateDataBody(XMLElement* msgElement,
                                        XMLElement* invokeNode) {
  auto partElement =
      msgElement->FirstChildElement(wsdlNs.FullName("part").c_str());
  auto dataElement =
      invokeNode->InsertNewChildElement(partElement->Attribute("name"));
  //添加type属性
  if (auto typeAttr = partElement->FindAttribute("type")) {
    auto typeValue = typeAttr->Value();
    dataElement->SetAttribute("xsi:type", typeValue);
    //例如type="soapenc:string",查找definitions中是否有soapenc属性
    string typeNs;
    if (DelegateNamespace::ScanNamespace(typeValue, typeNs)) {
      if (auto typeAttr = defineElement->FindAttribute(
              xmlNs.FullName(typeNs.c_str()).c_str())) {
        dataElement->SetAttribute(typeAttr->Name(), typeAttr->Value());
      }
    }
  }
  return dataElement;
}

BWSDLparser::DelegateNamespace::DelegateNamespace(const char* str) {
  m_namespace = str;
}

BWSDLparser::DelegateNamespace::DelegateNamespace(const string& str) {
  m_namespace = str;
}

bool BWSDLparser::DelegateNamespace::ScanNamespace(const char* str,
                                                   string& result) {
  for (size_t i = 0, n = strlen(str); i < n; ++i) {
    if (*(str + i) == ':') {
      result = string(str, i);
      return true;
    }
  }
  return false;
}

void BWSDLparser::DelegateNamespace::SetNamespace(const char* str) {
  m_namespace = str;
}

void BWSDLparser::DelegateNamespace::SetNamespace(const string& str) {
  m_namespace = str;
}

bool BWSDLparser::DelegateNamespace::LoadNsFromStr(const char* str) {
  for (size_t i = 0, n = strlen(str); i < n; ++i) {
    if (*(str + i) == ':') {
      m_namespace = string(str, i + 1);
      return true;
    }
  }
  return false;
}

//传入一个节点名，返回附加上命名空间的全名
string BWSDLparser::DelegateNamespace::FullName(const char* str) {
  return (m_namespace + str);
}

//传入一个节点名，返回去除了命名空间的节点名
// TODO提升效率
string BWSDLparser::DelegateNamespace::PartName(const char* str) {
  string fullname = str;
  if (!m_namespace.empty()) {
    size_t pos = m_namespace.size();
    if (m_namespace == fullname.substr(0, pos)) {
      return fullname.substr(pos);
    }
  }
  return fullname;
}

namespace wsdlUtil {

//截去后缀的缩写
string GetAbbrNameBySuffix(const char* str, const string& suffix) {
  string sName = str;
  std::transform(sName.begin(), sName.end(), sName.begin(), ::tolower);
  size_t pos = sName.size() - suffix.size();
  if (suffix == sName.substr(pos)) {
    return sName.substr(0, pos);
  }
  return sName;
}
}  // namespace wsdlUtil

}  // namespace xboard
}  // namespace xbrother