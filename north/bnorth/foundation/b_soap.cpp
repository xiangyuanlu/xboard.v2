#include "b_soap.h"

#include "b_wsdl_parser.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

using namespace std;
using namespace tinyxml2;

//如果有模板文件，直接从模板文件加载模板，否则重新从WSDL文件解析
bool BSoap::Init() {
  m_FSUServiceWSDL = m_SCServiceWSDL =
      "/home/xbrother/projects/xboard.v2/north/bnorth/HunanEP/configs/"
      "FSUService.wsdl";
  return CreateTemplate(BServiceType::SCService);
}

// TODO:从wsdl文件创建报文模板
/*
从wsdl文件中的binding解析报文模板。
由于B接口交互只有一个通用的调用方法，一个wsdl文件只需解析出一个收包和一个回包报文模板
*/
bool BSoap::CreateTemplate(BServiceType sType) {
  XMLDocument wsdlDoc;
  SoapTemplate *reqTemplate, *respTemplate;
  XMLError res;
  switch (sType) {
    case BServiceType::SCService:
      res = wsdlDoc.LoadFile(m_SCServiceWSDL.c_str());
      reqTemplate = &m_SCReqTemplate;
      respTemplate = &m_SCRespTemplate;
      break;
    case BServiceType::FSUService:
      res = wsdlDoc.LoadFile(m_FSUServiceWSDL.c_str());
      reqTemplate = &m_FSUReqTemplate;
      respTemplate = &m_FSURespTemplate;
      break;
    default:
      return false;
  }
  if (res != XML_SUCCESS) {
    const string& path =
        sType == BServiceType::SCService ? m_SCServiceWSDL : m_FSUServiceWSDL;
    Error("BNorth parse wsdl file {} error, errorName: {}", path,
          XMLDocument::ErrorIDToName(res));
    return false;
  }
  reqTemplate->xmlBody.Clear();
  respTemplate->xmlBody.Clear();
  BWSDLparser parser;
  int nodeDepth = parser.CreateTemplate(wsdlDoc, reqTemplate->xmlBody,
                                        respTemplate->xmlBody);
  if (nodeDepth < 1) {
    Error("BNorth parse template from wsdl file error");
    return false;
  }
  if (!reqTemplate->ReloadArgs(nodeDepth) ||
      !respTemplate->ReloadArgs(nodeDepth)) {
    Error("BNorth get conflicted node depths: wsdl-request-response={}-{}-{}",
          nodeDepth, reqTemplate->dataIndex, respTemplate->dataIndex);
    return false;
  }

  return true;
}

// SC/第三方向FSU发包
XMLElement* BSoap::GetSCRequest(const string_view& strBody,
                                XMLDocument& xmlBody,
                                pair<string, int>& pkType) {
  auto parseRes = xmlBody.Parse(strBody.data(), strBody.size());
  if (parseRes != XML_SUCCESS) {
    Error("BNorth parse SCRequest error, {}",
          XMLDocument::ErrorIDToName(parseRes));
    OpDebug("BNorth received SCRequest body: {}", strBody);
    return nullptr;
  }
  return m_SCReqTemplate.GetInfo(xmlBody, pkType);
}

// SC/第三方收到FSU的回包
XMLElement* BSoap::BuildSCResponse(XMLDocument& xmlBody,
                                   const pair<string, int>& pkType) {
  return m_SCRespTemplate.BuildInstance(xmlBody, pkType);
}

// FSU向SC/第三方发包
XMLElement* BSoap::BuildFSURequest(XMLDocument& xmlBody,
                                   const pair<string, int>& pkType) {
  return m_FSUReqTemplate.BuildInstance(xmlBody, pkType);
}

// FSU收到SC/第三方的回包
XMLElement* BSoap::GetFSUResponse(const string_view& strBody,
                                  XMLDocument& xmlBody,
                                  pair<string, int>& pkType) {
  auto parseRes = xmlBody.Parse(strBody.data(), strBody.size());
  if (parseRes != XML_SUCCESS) {
    Error("BNorth parse FSUResponse error, {}",
          XMLDocument::ErrorIDToName(parseRes));
    OpDebug("BNorth received FSUResponse body: {}", strBody);
    return nullptr;
  }
  return m_FSURespTemplate.GetInfo(xmlBody, pkType);
}

void BSoap::SoapTemplate::SetPath(const string& path) { m_path = path; }

bool BSoap::SoapTemplate::LoadTemplate(const string& path) {
  m_path = path;
  return LoadTemplate();
}

bool BSoap::SoapTemplate::LoadTemplate() {
  lock_guard<shared_mutex> lock(mtx);
  //调用LoadFile会自动调用Clear()
  auto res = xmlBody.LoadFile(m_path.c_str());
  if (XML_SUCCESS == res) {
    XMLElement* xmlElement = xmlBody.FirstChildElement();
    dataIndex = 1;
    // TODO:如果模板顶端子结点是一个属性，NoChildren会造成崩溃
    while (!xmlElement->NoChildren()) {
      xmlElement = xmlElement->LastChildElement();
      dataIndex++;
    }
    // Request或Response
    dataName = xmlElement->Name();
    //日志提示报文模板内容
    XMLPrinter printer;
    xmlBody.Accept(&printer);
    Info("Create BNorth soap template: {}", printer.CStr());
    available = true;
  } else {
    Error("BNorth load soap template file {} error, errorName: {}", m_path,
          XMLDocument::ErrorIDToName(res));
    available = false;
  }
  return available;
}

//重新加载参数，包括节点深度、数据节点名称
//如果参考节点深度和实际深度不一致，返回false
bool BSoap::SoapTemplate::ReloadArgs(int depth) {
  auto node = xmlBody.FirstChildElement();
  dataIndex = 1;
  while (node && !node->NoChildren()) {
    dataIndex++;
    node = node->LastChildElement();
  }
  dataName = node->Name();
  available = dataIndex == depth;
  return available;
}

void BSoap::SoapTemplate::Save() {
  shared_lock<shared_mutex> lock(mtx);
  xmlBody.SaveFile(m_path.c_str());
}

/**
 * @brief 使用模板初步解析完整的报文，使得业务只需要关注具体的Info
 *
 * @param targetBody 目标xml报文
 * @param pkType 解析出的报文类型;Code的缺省值为0
 * @return XMLElement*： Info节点指针
 */
XMLElement* BSoap::SoapTemplate::GetInfo(XMLDocument& targetBody,
                                         pair<string, int>& pkType) {
  //没必要校验所有header节点，只要节点层级和模板相同，且最小子节点名称相同即可
  auto msgNode = targetBody.FirstChildElement();
  for (int i = 1; i < dataIndex && msgNode; ++i) {
    msgNode = msgNode->LastChildElement();
  }
  //若正常结束，tempNode应该指向Request或Response节点
  if (dataName != msgNode->Name()) {
    Error("BNorth get wrong XMLElement {} which should be {} instead",
          msgNode->Name(), dataName);
    return nullptr;
  }
  // PK_Type节点
  if (auto typeNode = msgNode->FirstChildElement("PK_Type")) {
    if (auto nameNode = typeNode->FirstChildElement("Name")) {
      pkType.first = nameNode->GetText();
    }
    if (auto codeNode = typeNode->FirstChildElement("Code")) {
      pkType.second = codeNode->IntText();
    }
  }
  // Info节点
  msgNode = msgNode->FirstChildElement("Info");
  return msgNode ? msgNode : nullptr;
}

/**
 * @brief 使用模板创建一个空报文实例，使得业务只需要关注具体的Info
 *
 * @param targetBody 目标实例
 * @param pkType 需要创建的报文类型，当Code<=1时不添加Code节点
 * @return XMLElement* ： Info节点指针
 */
XMLElement* BSoap::SoapTemplate::BuildInstance(
    XMLDocument& targetBody, const pair<string, int>& pkType) {
  if (!available) return nullptr;
  xmlBody.DeepCopy(&targetBody);
  XMLElement* msgNode = targetBody.FirstChildElement();
  //查找到Request/Response节点
  for (int i = 1; i < dataIndex && msgNode; ++i) {
    msgNode = msgNode->LastChildElement();
  }
  auto typeNode = msgNode->InsertNewChildElement("PK_Type");
  typeNode->InsertNewChildElement("Name")->SetText(pkType.first.c_str());
  if (pkType.second > 1) {
    typeNode->InsertNewChildElement("Code")->SetText(pkType.second);
  }
  msgNode = msgNode->InsertNewChildElement("Info");
  return msgNode;
}

}  // namespace xboard
}  // namespace xbrother