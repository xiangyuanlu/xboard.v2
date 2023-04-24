
#include "soap_converter.h"

#include "soap_template.h"

namespace xbrother {
namespace xboard {

StringConverter::StringConverter(
    const std::shared_ptr<SoapTemplate>& soapTemplate)
    : m_template(soapTemplate) {}

//将SoapMessage转义，加上soap请求头，转成完整的报文
std::string StringConverter::ToSoapString(const SoapMessage& soapMessage) {
  return m_template->Pack(Escape(soapMessage.ToString()));
}

// XML格式字符串转义
std::string StringConverter::Escape(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (const char ch : str) {
    switch (ch) {
      case '&':
        result += "&amp;";
        break;
      case '<':
        result += "&lt;";
        break;
      case '>':
        result += "&gt;";
        break;
      case '"':
        result += "&quot;";
        break;
      case '\'':
        result += "&apos;";
        break;
      default:
        result += ch;
        break;
    }
  }
  return result;
}

SoapMessageConverter::SoapMessageConverter(
    const std::shared_ptr<SoapTemplate>& soapTemplate)
    : m_template(soapTemplate) {}

//从报文中剔除soap请求头，反转义，转化成SoapMessage结构
SoapMessage SoapMessageConverter::ToSoapMessage(const std::string_view& str) {
  auto escapedStr = m_template->Unpack(std::string(str.data(), str.size()));
  return SoapMessage(Unescape(escapedStr));
}

// XML格式字符串反转义
std::string SoapMessageConverter::Unescape(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (size_t i = 0; i < str.size(); i++) {
    if (str[i] == '&') {  // 找到一个转义序列
      size_t j = i + 1;
      while (j < str.size() && str[j] != ';') j++;  // 找到序列的结束位置
      if (j == str.size()) {      // 没有找到序列的结束位置
        result += str.substr(i);  // 将剩余的字符串添加到结果中
        break;
      }
      std::string seq = str.substr(i, j - i + 1);  // 提取转义序列
      i = j;  // 更新下一个字符的位置
      // 检查转义序列
      if (seq == "&amp;") {
        result += '&';
      } else if (seq == "&lt;") {
        result += '<';
      } else if (seq == "&gt;") {
        result += '>';
      } else if (seq == "&quot;") {
        result += '"';
      } else if (seq == "&apos;") {
        result += '\'';
      } else {
        result += seq;  // 如果无法识别转义序列，则将其添加到结果中
      }
    } else {
      result += str[i];  // 将非转义字符添加到结果中
    }
  }
  return result;
}

}  // namespace xboard
}  // namespace xbrother
