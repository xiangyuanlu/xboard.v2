#include "b_wsdl_parser.h"

#include <algorithm>
namespace xbrother {
namespace xboard {

using namespace std;
using namespace tinyxml2;

//从wsdl文件解析收发报文的模板，模板在外面清空
bool BWSDLparser::CreateTemplate(XMLDocument& wsdlDoc, XMLDocument& reqTemp,
                                 XMLDocument& respTemp) {
  // 0-获取wsdl相关节点*******************
  //第一个节点即definitions节点
  auto defineElement = wsdlDoc.FirstChildElement();
  //全局wsdl命名空间
  DelegateNamespace wsdlNs;
  wsdlNs.LoadNsFromStr(defineElement->Name());
  //属性命名空间
  DelegateNamespace xmlNs("xmlns:");
  auto wsdlAttr = defineElement->FirstAttribute();
  while (wsdlAttr) {
    if (xmlNs.LoadNsFromStr(wsdlAttr->Value())) break;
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
  DelegateNamespace tempNs("soapenv:");
  auto envNode = reqTemp.NewElement(tempNs.FullName("Envelope").c_str());
  // xsd
  wsdlAttr = defineElement->FindAttribute(xmlNs.FullName("xsd").c_str());
  if (wsdlAttr) {
    envNode->SetAttribute(wsdlAttr->Name(), wsdlAttr->Value());
  } else {
    envNode->SetAttribute(xmlNs.FullName("xsd").c_str(),
                          "http://www.w3.org/2001/XMLSchema");
  }
  // xsi
  string xsiValue =
      envNode->FindAttribute(xmlNs.FullName("xsd").c_str())->Value() +
      string("-instance");
  envNode->SetAttribute(xmlNs.FullName("xsi").c_str(), xsiValue.c_str());
  // soapenv
  envNode->SetAttribute(xmlNs.FullName("soapenv").c_str(),
                        "http://schemas.xmlsoap.org/soap/envelope/");
  //业务命名空间
  DelegateNamespace businessNs;
  wsdlAttr = defineElement->FindAttribute("targetNamespace");
  if (wsdlAttr) {
    envNode->SetAttribute(xmlNs.FullName(sName.c_str()).c_str(),
                          wsdlAttr->Value());
    businessNs.SetNamespace(sName + ':');
  }

  //添加Header和body节点
  envNode->InsertNewChildElement(tempNs.FullName("Header").c_str());
  auto node = envNode->InsertNewChildElement(tempNs.FullName("Body").c_str());

  // invoke节点
  auto invokeName = portTypeOperation->Attribute("name");
  auto reqInvoke =
      node->InsertNewChildElement(businessNs.FullName(invokeName).c_str());
  // 2以下报文内容，request和response可能不一样
  reqTemp.DeepCopy(&respTemp);
  auto respInvoke = respTemp.FirstChildElement();
  while (!respInvoke->NoChildren()) {
    respInvoke = respInvoke->FirstChildElement();
  }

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
      auto partElement =
          msgElement->FirstChildElement(wsdlNs.FullName("part").c_str());
      reqDataElement =
          reqInvoke->InsertNewChildElement(partElement->Attribute("name"));
      //添加type属性
      if (auto typeAttr = partElement->FindAttribute("type")) {
        auto typeValue = typeAttr->Value();
        reqDataElement->SetAttribute("xsi:type", typeValue);
        DelegateNamespace typeNs;
        if (typeNs.LoadNsFromStr(typeValue)) {
          if (auto typeAttr = defineElement->FindAttribute(
                  xmlNs.FullName(typeNs.GetNameSpace().c_str()).c_str())) {
            reqDataElement->SetAttribute(typeAttr->Name(), typeAttr->Value());
          }
        }
      }
      reqDataElement->InsertNewChildElement("Request");
    }
    if (strcmp(msgNs.PartName(respMsgName).c_str(),
               msgElement->Attribute("name")) == 0) {
      auto partElement =
          msgElement->FirstChildElement(wsdlNs.FullName("part").c_str());
      respDataElement =
          respInvoke->InsertNewChildElement(partElement->Attribute("name"));
      //添加type属性
      if (auto typeAttr = partElement->FindAttribute("type")) {
        auto typeValue = typeAttr->Value();
        respDataElement->SetAttribute("xsi:type", typeValue);
        DelegateNamespace typeNs;
        if (typeNs.LoadNsFromStr(typeValue)) {
          if (auto typeAttr = defineElement->FindAttribute(
                  xmlNs.FullName(typeNs.GetNameSpace().c_str()).c_str())) {
            respDataElement->SetAttribute(typeAttr->Name(), typeAttr->Value());
          }
        }
      }
      respDataElement->InsertNewChildElement("Response");
    }
    msgElement = msgElement->NextSiblingElement();
  }
  if (!reqDataElement || !respDataElement) return false;
  //填充request和response的data节点属性
  while (bindingOperation) {
    //其实就一个operation
    if (strcmp(bindingOperation->Attribute("name"), invokeName) == 0) {
      break;
    }
    bindingOperation = bindingOperation->NextSiblingElement();
  }
  if (!bindingOperation) return false;
  //设置Request invoke属性
  auto bindingAttr =
      bindingOperation->FirstChildElement(wsdlNs.FullName("input").c_str())
          ->FirstChildElement()
          ->FirstAttribute();
  while (bindingAttr) {
    reqInvoke->SetAttribute(tempNs.FullName(bindingAttr->Name()).c_str(),
                            bindingAttr->Value());
    bindingAttr = bindingAttr->Next();
  }

  //设置Response invoke属性
  bindingAttr =
      bindingOperation->FirstChildElement(wsdlNs.FullName("output").c_str())
          ->FirstChildElement()
          ->FirstAttribute();
  while (bindingAttr) {
    respInvoke->SetAttribute(tempNs.FullName(bindingAttr->Name()).c_str(),
                             bindingAttr->Value());
    bindingAttr = bindingAttr->Next();
  }

  return true;
}

BWSDLparser::DelegateNamespace::DelegateNamespace(const char* str) {
  m_namespace = str;
}

BWSDLparser::DelegateNamespace::DelegateNamespace(const string& str) {
  m_namespace = str;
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