#include "b_soap.h"

#include "pkg/util/log/log.h"
using namespace std;

namespace xbrother {
namespace xboard {
using namespace tinyxml2;

// TODO:从wsdl文件创建报文模板
bool BSoap::CreateTemplate(const std::string& wsdlPath) {
  m_template.xmlBody.SaveFile(m_templatePath.c_str());
  m_templateAvailable = true;
  return true;
}

/**
 * @brief 从xml模板或空报文样例加载报文模板
 一般结构如下：
 <Envelope>
  <Body>
    <invoke>
      <xmlData/>
    </invoke>
  </Body>
 </Envelope>
 * @return false：当xml解析失败时
 */
bool BSoap::LoadTemplate() {
  //调用LoadFile会自动调用Clear()
  auto res = m_template.xmlBody.LoadFile(m_templatePath.c_str());
  if (XML_SUCCESS == res) {
    XMLElement* xmlElement = m_template.xmlBody.FirstChildElement();
    m_template.dataIndex = 1;
    // TODO:如果模板顶端子结点是一个属性，NoChildren会造成崩溃
    while (!xmlElement->NoChildren()) {
      xmlElement = xmlElement->LastChildElement();
      m_template.dataIndex++;
    }
    m_template.dataName = xmlElement->Name();
    //日志提示报文模板内容
    XMLPrinter printer;
    m_template.xmlBody.Accept(&printer);
    Info("Create BNorth soap template: {}", printer.CStr());
    m_templateAvailable = true;
  } else {
    Error("BNorth load soap template file {} error, errorName: {}",
          m_templatePath, XMLDocument::ErrorIDToName(res));
    m_templateAvailable = false;
  }
  return m_templateAvailable;
}

/**
 * @brief 使用模板初步解析完整的报文，使得业务只需要关注具体的Info
 *
 * @param strBody 原始报文字符串
 * @param xmlBody 用于保持xml报文生命周期
 * @param pk_type 解析出的报文类型;Code的缺省值为0
 * @return XMLElement*： Info节点指针
 */
XMLElement* BSoap::GetInfo(const std::string_view& strBody,
                           XMLDocument& xmlBody,
                           std::pair<string, int>& pk_type) {
  if (!m_templateAvailable) return nullptr;
  auto res = xmlBody.Parse(strBody.data());
  if (XML_SUCCESS != res) {
    Error("BNorth parse soap msg {} error, errorName: {}", strBody,
          XMLDocument::ErrorIDToName(res));
    return nullptr;
  }
  //没必要校验所有header节点，只要节点层级和模板相同，且最小子节点名称相同即可
  XMLElement* msgNode = xmlBody.FirstChildElement();
  for (int i = 1; i < m_template.dataIndex && msgNode; ++i) {
    msgNode = msgNode->LastChildElement();
  }
  //若正常结束，tempNode应该指向xmldata节点
  if (m_template.dataName != msgNode->Name()) {
    Error(
        "BNorth get wrong XMLElement when parse {}, "
        "somewhere its node name should be {} instead of {}",
        strBody, m_template.dataName, msgNode->Name());
    return nullptr;
  }
  // Request或Response
  if (msgNode = msgNode->LastChildElement()) {
    // PK_Type节点
    if (auto typeNode = msgNode->FirstChildElement("PK_Type")) {
      if (auto nameNode = typeNode->FirstChildElement("Name")) {
        pk_type.first = nameNode->GetText();
      }
      if (auto codeNode = typeNode->FirstChildElement("Code")) {
        pk_type.second = codeNode->IntText();
      }
    }
    // Info节点
    if (msgNode = msgNode->FirstChildElement("Info")) {
      return msgNode;
    }
  }
  return nullptr;
}

/**
 * @brief 使用模板创建一个空报文，使得业务只需要关注具体的Info
 *
 * @param xmlBody 用于保持xml报文生命周期
 * @param pkType 需要创建的报文类型，当Code<=1时不添加Code节点
 * @param msg_type Request或Response
 * @return XMLElement* ： Info节点指针
 */
XMLElement* BSoap::CreateInfo(tinyxml2::XMLDocument& xmlBody,
                              const std::pair<string, int>& pkType,
                              const std::string& msg_type) {
  if (!m_templateAvailable) return nullptr;
  m_template.xmlBody.DeepCopy(&xmlBody);
  XMLElement* msgNode = xmlBody.FirstChildElement();
  for (int i = 1; i < m_template.dataIndex && msgNode; ++i) {
    msgNode = msgNode->LastChildElement();
  }
  msgNode = msgNode->InsertNewChildElement(msg_type.c_str());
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