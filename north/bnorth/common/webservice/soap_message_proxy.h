#pragma once
#include "soap_converter.h"

namespace xbrother {
namespace xboard {

class SoapMessageProxy {
 public:
  SoapMessageProxy() = default;
  SoapMessageProxy(const std::shared_ptr<IStringConverter>& strCvt,
                   const std::shared_ptr<ISoapMessageConverter>& msgCvt)
      : m_stringConverter(strCvt), m_messageConverter(msgCvt) {}

 public:
  void SetStringConverter(const std::shared_ptr<IStringConverter>& strCvt) { m_stringConverter = strCvt; }
  const std::shared_ptr<IStringConverter>& GetStringConverter() { return m_stringConverter; }

  void SetSoapMessageConverter(const std::shared_ptr<ISoapMessageConverter>& msgCvt) { m_messageConverter = msgCvt; }
  const std::shared_ptr<ISoapMessageConverter>& GetSoapMessageConverter() { return m_messageConverter; }

  std::string Encode(const SoapMessage& SoapMessage, const std::string& reqHeader) {
    return m_stringConverter->ToSoapString(SoapMessage, reqHeader);
  }

  std::string Encode(const SoapMessage& SoapMessage, const std::string& reqHeader, std::string& outStr) {
    return m_stringConverter->ToSoapString(SoapMessage, reqHeader, outStr);
  }

  bool Decode(const std::string_view& str, SoapMessage& soapMessage) {
    return m_messageConverter->ToSoapMessage(str, soapMessage);
  }

  bool Decode(const std::string_view& str, std::string& soapMessage) {
    return m_messageConverter->ToSoapMessage(str, soapMessage);
  }

 private:
  std::shared_ptr<IStringConverter> m_stringConverter;
  std::shared_ptr<ISoapMessageConverter> m_messageConverter;
};

}  // namespace xboard
}  // namespace xbrother