#pragma once
#include "soap_converter.h"

namespace xbrother {
namespace xboard {

class SoapMessageProxy {
 public:
  SoapMessageProxy() = default;
  SoapMessageProxy(std::unique_ptr<IStringConverter>&& strCvt, std::unique_ptr<ISoapMessageConverter>&& msgCvt)
      : m_stringConverter(std::move(strCvt)), m_messageConverter(std::move(msgCvt)) {}

 public:
  void SetStringConverter(std::unique_ptr<IStringConverter>&& strCvt) { m_stringConverter.swap(strCvt); }

  void SetSoapMessageConverter(std::unique_ptr<ISoapMessageConverter>&& msgCvt) { m_messageConverter.swap(msgCvt); }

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
  std::unique_ptr<IStringConverter> m_stringConverter;
  std::unique_ptr<ISoapMessageConverter> m_messageConverter;
};

}  // namespace xboard
}  // namespace xbrother