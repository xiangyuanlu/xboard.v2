#include "soap_template.h"

#include "pkg/util/log/log.h"
#include "soap_define.h"
#include "soap_util.h"

namespace xbrother {
namespace xboard {

SoapTemplate::SoapTemplate(std::string templateBody) : dataDepth(0), available(false) { Parse(templateBody); }

bool SoapTemplate::ParseFile(const std::string& path) {
  rapidxml::file<> xmlfile(path.c_str());
  return Parse(xmlfile.data());
}

bool SoapTemplate::Parse(std::string templateBody) {
  if (available) {
    //如果已经有了，先检查是否有必要重新解析
    if (templateBody == (m_content.first + m_content.second)) return true;
  }
  return Parse(&templateBody.front());
}

bool SoapTemplate::Parse(const rapidxml::xml_document<>& sourceDoc) {
  rapidxml::xml_node<char>* node;
  if (!(node = sourceDoc.first_node())) return false;
  std::lock_guard<std::shared_mutex> locker(mtx);
  //<Envelope><Body><invoke><xmlData>
  dataDepth = 4;
  node = GetDeepestNode(node);
  dataName = node->name();
  if (dataName.empty()) return false;
  std::string formatXML;
  rapidxml::print(std::back_inserter(formatXML), sourceDoc, rapidxml::print_no_indenting);
  available = LoadTemplate(formatXML);
  return available;
}

//获取模板原文
std::string SoapTemplate::GetSourceTemplate() { return m_content.first + m_content.second; }

/**
 * @brief 使用soapmessage浇筑模板，构建一个soap报文
 *
 * @param msgBody 序列化的soapmessage
 * @return soap报文
 */
std::string SoapTemplate::Pack(const std::string& msgBody) {
  //忽略格式，直接拼接
  return m_content.first + msgBody + m_content.second;
}

//获取序列化、转义的soapmessage
bool SoapTemplate::Unpack(std::string soapBody, std::string& result) {
  //由于报文可能含有格式，不宜直接使用字符串操作
  rapidxml::xml_document<> doc;
  try {
    doc.parse<0>(&soapBody.front());
  } catch (const std::exception& e) {
    Error("bnorth: parse SoapMessage:{} error: {}", soapBody, e.what());
    return false;
  };
  auto node = doc.first_node();
  if (!node) {
    Error("bnorth: parse SoapMessage:{} result no xml node", soapBody);
    return false;
  }
  rapidxml::xml_node<char>* tempNode;
  for (int i = 1; i < dataDepth; i++) {
    tempNode = node->first_node();
    if (!tempNode) break;
    if (node->last_node()) tempNode = node->last_node();
    node = tempNode;
  }
  std::string nodeName(node->name(), node->name_size());
  auto delPos = nodeName.find(':');
  if (delPos != std::string::npos) nodeName = nodeName.substr(delPos + 1);
  //不是message定义的名称
  if (nodeName != dataName) {
    Error("bnorth: not support SoapMessage name: {}, it maybe {} ?", nodeName, dataName);
    return false;
  }
  result = node->value();
  //去除包尾空白
  while (result.size() > 0 && (result.back() == '\r' || result.back() == '\n')) {
    result.pop_back();
  }
  return true;
}

void SoapTemplate::Save() {}
void SoapTemplate::SaveAs(const std::string& path) {}

bool SoapTemplate::Parse(char* source) {
  rapidxml::xml_document<> doc;
  try {
    doc.parse<0>(source);
  } catch (const std::exception& e) {
    Error("bnorth: SoapTemplate parse error: {}", e.what());
    return false;
  };
  return Parse(doc);
}

//将source以dataName为中间节点拆分，dataName一定是空子结点
bool SoapTemplate::LoadTemplate(const std::string& source) {
  std::size_t slen = source.size(), leftPos;
  //正向找到第dataDepth次<，提高精度并缩小范围
  int matchTime = 0;
  for (std::size_t i = 0; i < slen; i++) {
    if (source[i] == '<') {
      matchTime++;
      if (matchTime == dataDepth) {
        leftPos = i;
        break;
      }
    }
  }
  if (matchTime != dataDepth) return false;
  std::size_t endPos, closePos;
  //以leftPos为起点查找第一次出现<dataName的位置
  while ((leftPos = source.find("<" + dataName, leftPos)) != std::string::npos) {
    //找到<dataName>的结束位置
    if ((endPos = source.find(">", leftPos)) == std::string::npos) return false;
    //如果是<dataName/>形式的空子结点(大多数情况)，直接结束
    if (source[endPos - 1] == '/') {
      m_content.first = MessageDefine::XML_DEFINE + source.substr(0, endPos - 1) + ">";
      m_content.second = "</" + dataName + ">" + source.substr(endPos + 1);
      return true;
    }
    //尝试查找</dataName>
    closePos = source.find("</" + dataName + ">", endPos);
    // 如果当前节点存在子节点，跳过
    auto strtemp = source.substr(endPos + 1, closePos - endPos - 1);
    if (strtemp.find("<") != std::string::npos) {
      leftPos = endPos + 1;
      continue;
    }
    m_content.first = MessageDefine::XML_DEFINE + source.substr(0, endPos + 1);
    m_content.second = source.substr(closePos);
    return true;
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother