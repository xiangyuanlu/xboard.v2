//使用模板，将报文和message对象互相转化
// PS:SoapMessage添加到Soap报文中需要转义
#pragma once
#include "soap_message.h"

namespace xbrother {
namespace xboard {

class SoapTemplate;

class IStringConverter {
 public:
  virtual std::string ToSoapString(const SoapMessage& soapMessage) = 0;
};

class ISoapMessageConverter {
 public:
  virtual SoapMessage ToSoapMessage(const std::string_view& str) = 0;
};

class StringConverter : public IStringConverter {
 public:
  StringConverter(const std::shared_ptr<SoapTemplate>& soapTemplate);

  virtual ~StringConverter() = default;

  virtual std::string ToSoapString(const SoapMessage& soapMessage);

 private:
  std::string Escape(const std::string& str);

  std::shared_ptr<SoapTemplate> m_template;
};

class SoapMessageConverter : public ISoapMessageConverter {
 public:
  SoapMessageConverter(const std::shared_ptr<SoapTemplate>& soapTemplate);
  virtual ~SoapMessageConverter() = default;

  virtual SoapMessage ToSoapMessage(const std::string_view& str);

 private:
  std::string Unescape(const std::string& str);

  std::shared_ptr<SoapTemplate> m_template;
};

// class SafetyStringConverter : public StringConverter {};

}  // namespace xboard
}  // namespace xbrother