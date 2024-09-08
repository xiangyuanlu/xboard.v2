
#include "soap_converter.h"

#include "pkg/util/crypto/sha.h"
#include "pkg/util/log/log.h"
#include "soap_define.h"
#include "soap_util.h"

namespace xbrother {
namespace xboard {

//将SoapMessage转义，加上soap请求头，转成完整的报文
std::string StringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();
  msgStr = "<" + reqHeader + ">" + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;
  return m_template->Pack(EscapeXML(msgStr));
}

std::string StringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                          std::string& outStr) {
  auto msgStr = soapMessage.ToString();
  msgStr = "<" + reqHeader + ">" + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;
  outStr = msgStr;
  return m_template->Pack(EscapeXML(msgStr));
}

//在SoapMessage上添加时间戳，转义，加上soap请求头，转成完整的报文
std::string TimeStampStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

//在SoapMessage上添加时间戳，转义，加上soap请求头，转成完整的报文
std::string TimeStampStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                                   std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

//在SoapMessage上添加sha256签名，转义，加上soap请求头，转成完整的报文
std::string SignStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(msgStr + timeStamp + m_password);
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

std::string SignStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                              std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(StringToUTF8(msgStr + timeStamp + m_password));
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

//在SoapMessage上添加时间戳和sha256签名，转义，加上soap请求头，转成完整的报文
std::string AllStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(msgStr + timeStamp + m_password);
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

std::string AllStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                             std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(StringToUTF8(msgStr + timeStamp + m_password));
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(EscapeXML(msgStr));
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

  return m_template->Pack(EscapeXML(msgStr));
}

std::string SafetyStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                                std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(StringToUTF8(msgStr + timeStamp + m_password));
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(EscapeXML(msgStr));
}

//从报文中剔除soap请求头，反转义，转化成SoapMessage结构
bool SoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  //去除消息头得到数据内容
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  //转义得到request/response节点
  auto validMsg = UnescapeXML(escapedMsg);
  return result.Load(validMsg);
}

//从报文中剔除soap请求头，反转义,获取字符串原文
bool SoapMessageConverter::ToSoapMessage(const std::string_view& str, std::string& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  result = UnescapeXML(escapedMsg);
  return true;
}

//从报文中剔除soap请求头，反转义，验证时间戳和签名，转化成SoapMessage结构
bool SafetySoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = UnescapeXML(escapedMsg);

  //验证时间戳和签名
  //由于需要使用SoapMessage内容计算签名，不能直接使用xml解析，会破坏格式

  //找到SoapMessage的开始和结束位置，即第二个<和倒数第二个>的位置
  //<Request> <><> </Request>

  auto leftParPos = validMsg.find('<', 6);
  auto strSize = validMsg.size();
  std::string_view frontStr(validMsg.c_str(), strSize - 6);
  auto rightParPos = frontStr.find_last_of('>');
  if (leftParPos == std::string::npos || rightParPos == std::string::npos) return false;

  auto nodeAttributes = GetXMLAttributes(validMsg.substr(0, leftParPos));

  //时间戳
  auto timeStampIt = nodeAttributes.find("TimeStamp");
  if (timeStampIt == nodeAttributes.end()) {
    Error("bnorth: receive message without TimeStamp");
    return false;
  }
  if (GetTimeSpent(timeStampIt->second) >= 10) {
    Error("bnorth: the reception time {} was more than 10 minutes", timeStampIt->second);
    return false;
  }

  //签名
  auto signIt = nodeAttributes.find("Sign");
  if (signIt == nodeAttributes.end()) {
    Error("bnorth: receive message without Sign");
    return false;
  }

  validMsg = validMsg.substr(leftParPos, rightParPos - leftParPos + 1);

  if (m_varifyEnable) {
    //在开启验证情况下才计算和比较签名
    auto utf8msg = StringToUTF8(validMsg + timeStampIt->second + m_password);
    auto sign = crypto::SHA256(utf8msg);
    if (sign != signIt->second) {
      Error("bnorth: Sign received {} different from calculated {}", signIt->second, sign);
      return false;
    }
  }

  return result.Load(validMsg);
}

//从报文中剔除soap请求头，反转义，验证时间戳，转化成SoapMessage结构
bool TimestampSoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = UnescapeXML(escapedMsg);

  //验证时间戳和签名
  //由于需要使用SoapMessage内容计算签名，不能直接使用xml解析，会破坏格式

  //找到SoapMessage的开始和结束位置，即第二个<和倒数第二个>的位置
  //<Request> <><> </Request>

  auto leftParPos = validMsg.find('<', 6);
  auto strSize = validMsg.size();
  std::string_view frontStr(validMsg.c_str(), strSize - 6);
  auto rightParPos = frontStr.find_last_of('>');
  if (leftParPos == std::string::npos || rightParPos == std::string::npos) return false;

  auto nodeAttributes = GetXMLAttributes(validMsg.substr(0, leftParPos));

  //时间戳
  auto timeStampIt = nodeAttributes.find("TimeStamp");
  if (timeStampIt == nodeAttributes.end()) {
    Error("bnorth: receive message without TimeStamp");
    return false;
  }
  if (GetTimeSpent(timeStampIt->second) >= 10) {
    Error("bnorth: the reception time {} was more than 10 minutes", timeStampIt->second);
    return false;
  }
  return result.Load(validMsg);
}

//从报文中剔除soap请求头，反转义，验证签名，转化成SoapMessage结构
bool SignSoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = UnescapeXML(escapedMsg);

  //验证时间戳和签名
  //由于需要使用SoapMessage内容计算签名，不能直接使用xml解析，会破坏格式

  //找到SoapMessage的开始和结束位置，即第二个<和倒数第二个>的位置
  //<Request> <><> </Request>

  auto leftParPos = validMsg.find('<', 6);
  auto strSize = validMsg.size();
  std::string_view frontStr(validMsg.c_str(), strSize - 6);
  auto rightParPos = frontStr.find_last_of('>');
  if (leftParPos == std::string::npos || rightParPos == std::string::npos) return false;

  auto nodeAttributes = GetXMLAttributes(validMsg.substr(0, leftParPos));

  //时间戳
  auto timeStampIt = nodeAttributes.find("TimeStamp");
  if (timeStampIt == nodeAttributes.end()) {
    Error("bnorth: receive message without TimeStamp");
    return false;
  }
  if (GetTimeSpent(timeStampIt->second) >= 10) {
    Error("bnorth: the reception time {} was more than 10 minutes", timeStampIt->second);
    return false;
  }

  //签名
  auto signIt = nodeAttributes.find("Sign");
  if (signIt == nodeAttributes.end()) {
    Error("bnorth: receive message without Sign");
    return false;
  }

  validMsg = validMsg.substr(leftParPos, rightParPos - leftParPos + 1);

  if (m_varifySign) {
    //在开启验证情况下才计算和比较签名
    auto utf8msg = StringToUTF8(validMsg + timeStampIt->second + m_password);
    auto sign = crypto::SHA256(utf8msg);
    if (sign != signIt->second) {
      Error("bnorth: Sign received {} different from calculated {}", signIt->second, sign);
      return false;
    }
  }

  return result.Load(validMsg);
}

//从报文中剔除soap请求头，反转义，验证时间戳和签名，转化成SoapMessage结构
bool AllSoapMessageConverter::ToSoapMessage(const std::string_view& str, SoapMessage& result) {
  std::string escapedMsg;
  if (!m_template->Unpack(std::string(str.data(), str.size()), escapedMsg)) return false;
  auto validMsg = UnescapeXML(escapedMsg);

  //验证时间戳和签名
  //由于需要使用SoapMessage内容计算签名，不能直接使用xml解析，会破坏格式

  //找到SoapMessage的开始和结束位置，即第二个<和倒数第二个>的位置
  //<Request> <><> </Request>

  auto leftParPos = validMsg.find('<', 6);
  auto strSize = validMsg.size();
  std::string_view frontStr(validMsg.c_str(), strSize - 6);
  auto rightParPos = frontStr.find_last_of('>');
  if (leftParPos == std::string::npos || rightParPos == std::string::npos) return false;

  auto nodeAttributes = GetXMLAttributes(validMsg.substr(0, leftParPos));

  //时间戳
  auto timeStampIt = nodeAttributes.find("TimeStamp");
  if (timeStampIt == nodeAttributes.end()) {
    Error("bnorth: receive message without TimeStamp");
    return false;
  }
  if (m_verifyTimestamp && GetTimeSpent(timeStampIt->second) >= 10) {
    Error("bnorth: the reception time {} was more than 10 minutes", timeStampIt->second);
    return false;
  }

  //签名
  auto signIt = nodeAttributes.find("Sign");
  if (signIt == nodeAttributes.end()) {
    Error("bnorth: receive message without Sign");
    return false;
  }

  validMsg = validMsg.substr(leftParPos, rightParPos - leftParPos + 1);

  if (m_varifySign) {
    //在开启验证情况下才计算和比较签名
    auto utf8msg = StringToUTF8(validMsg + timeStampIt->second + m_password);
    auto sign = crypto::SHA256(utf8msg);
    if (sign != signIt->second) {
      Error("bnorth: Sign received {} different from calculated {}", signIt->second, sign);
      return false;
    }
  }

  return result.Load(validMsg);
}

}  // namespace xboard
}  // namespace xbrother
