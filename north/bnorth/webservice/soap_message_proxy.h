#pragma once
#include "soap_converter.h"

namespace xbrother {
namespace xboard {

class SoapMessageProxy {
 public:
  SoapMessageProxy(std::unique_ptr<IStringConverter> strCvt,
                   std::unique_ptr<ISoapMessageConverter> msgCvt) {
    m_stringConverter.swap(strCvt);
    m_messageConverter.swap(msgCvt);
  }

 public:
  std::string Encode(const SoapMessage& SoapMessage) {
    return m_stringConverter->ToSoapString(SoapMessage);
  }

  SoapMessage Decode(const std::string_view& str) {
    return m_messageConverter->ToSoapMessage(str);
  }

 private:
  std::unique_ptr<IStringConverter> m_stringConverter;
  std::unique_ptr<ISoapMessageConverter> m_messageConverter;
};

}  // namespace xboard
}  // namespace xbrother