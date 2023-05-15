
#include "soap_converter.h"

#include "pkg/util/crypto/sha.h"
#include "soap_define.h"
#include "soap_template.h"
#include "soap_util.h"

namespace xbrother {
namespace xboard {

//将SoapMessage转义，加上soap请求头，转成完整的报文
std::string StringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();
  msgStr = "<" + reqHeader + ">" + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;
  return m_template->Pack(Escape(msgStr));
}

std::string StringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                          std::string& outStr) {
  auto msgStr = soapMessage.ToString();
  msgStr = "<" + reqHeader + ">" + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;
  outStr = msgStr;
  return m_template->Pack(Escape(msgStr));
}

//在SoapMessage上添加时间戳和sha256签名，转义，加上soap请求头，转成完整的报文
std::string SafetyStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(msgStr + timeStamp + m_password);
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  return m_template->Pack(Escape(msgStr));
}

std::string SafetyStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                                std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(msgStr + timeStamp + m_password);
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(Escape(msgStr));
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

//从报文中剔除soap请求头，反转义，转化成SoapMessage结构
bool SoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = Unescape(escapedMsg);
  return result.Load(validMsg);
}

//从报文中剔除soap请求头，反转义,获取字符串原文
bool SoapMessageConverter::ToSoapMessage(const std::string_view& str, std::string& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  result = Unescape(escapedMsg);
  return true;
}

//从报文中剔除soap请求头，反转义，验证时间戳和签名，转化成SoapMessage结构
bool SafetySoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = Unescape(escapedMsg);

  //验证时间戳和签名
  //由于需要使用SoapMessage内容计算签名，不能直接使用xml解析，会破坏格式

  //找到SoapMessage的开始和结束位置，即第二个<和倒数第二个>的位置
  //<Request> <><> </Request>

  auto leftParPos = validMsg.find('<', 6);
  auto rightParPos = validMsg.find_last_of('>', 6);
  if (leftParPos == std::string::npos || rightParPos == std::string::npos) return false;
  auto nodeAttributes = GetXMLAttributes(validMsg.substr(0, leftParPos));

  //时间戳
  auto timeStampIt = nodeAttributes.find("TimeStamp");
  if (timeStampIt == nodeAttributes.end()) return false;
  if (GetTimeSpent(timeStampIt->second) >= 10) return false;

  //签名
  auto signIt = nodeAttributes.find("Sign");
  if (signIt == nodeAttributes.end()) return false;

  validMsg = validMsg.substr(leftParPos, rightParPos - leftParPos);

  auto sign = crypto::SHA256(validMsg + timeStampIt->second + m_password);
  if (sign != signIt->second) return false;

  return result.Load(validMsg);
}

// XML格式字符串反转义
std::string SoapMessageConverter::Unescape(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (size_t i = 0; i < str.size(); i++) {
    if (str[i] == '&') {  // 找到一个转义序列
      size_t j = i + 1;
      while (j < str.size() && str[j] != ';') j++;  // 找到序列的结束位置
      if (j == str.size()) {                        // 没有找到序列的结束位置
        result += str.substr(i);                    // 将剩余的字符串添加到结果中
        break;
      }
      std::string seq = str.substr(i, j - i + 1);  // 提取转义序列
      i = j;                                       // 更新下一个字符的位置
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
