//使用模板，将报文和message对象互相转化
// PS:SoapMessage添加到Soap报文中需要转义
#pragma once

#include "soap_message.h"
#include "soap_template.h"

namespace xbrother {
namespace xboard {

//格式转化接口定义
class IStringConverter {
 public:
  //转成soap报文
  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) = 0;
  //转成soap报文，同时将装填过程中的message赋给outStr
  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                   std::string& outStr) = 0;
};

class ISoapMessageConverter {
 public:
  virtual bool ToSoapMessage(const std::string_view& str, SoapMessage& result) = 0;
  //获取消息原文
  virtual bool ToSoapMessage(const std::string_view& str, std::string& result) = 0;
};

// SoapMessage转成string

class StringConverter : public IStringConverter {
 public:
  StringConverter(const std::shared_ptr<SoapTemplate>& soapTemplate) : m_template(soapTemplate) {}

  virtual ~StringConverter() = default;

  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader);

  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader, std::string& outStr);

 protected:
  std::shared_ptr<SoapTemplate> m_template;
};

//添加时间戳和签名的string转换器
class SafetyStringConverter : public StringConverter {
 public:
  SafetyStringConverter(const std::shared_ptr<SoapTemplate>& soapTemplate, const std::string& password)
      : StringConverter(soapTemplate), m_password(password) {}

  virtual ~SafetyStringConverter() = default;

  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader);

  virtual std::string ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader, std::string& outStr);

 private:
  std::string m_password;
};

// string转成SoapMessage

class SoapMessageConverter : public ISoapMessageConverter {
 public:
  SoapMessageConverter(const std::shared_ptr<SoapTemplate>& soapTemplate) : m_template(soapTemplate) {}
  virtual ~SoapMessageConverter() = default;

  virtual bool ToSoapMessage(const std::string_view& str, SoapMessage& result);

  virtual bool ToSoapMessage(const std::string_view& str, std::string& result);

 protected:
  std::shared_ptr<SoapTemplate> m_template;
};

//添加时间戳和签名的SoapMessage转换器
class SafetySoapMessageConverter : public SoapMessageConverter {
 public:
  SafetySoapMessageConverter(const std::shared_ptr<SoapTemplate>& soapTemplate, const std::string& password,
                             bool varifyEnable = false)
      : SoapMessageConverter(soapTemplate), m_password(password), m_varifyEnable(varifyEnable) {}

  virtual ~SafetySoapMessageConverter() = default;

  virtual bool ToSoapMessage(const std::string_view& str, SoapMessage& result);

 private:
  std::string m_password;
  //验证开关，在非必须情况下关闭签名验证以继续流程
  bool m_varifyEnable;
};

}  // namespace xboard
}  // namespace xbrother