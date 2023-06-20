#include "soap_template_mgr.h"

#include <unistd.h>

#include "pkg/util/log/log.h"
#include "wsdl/template_builder.h"

namespace xbrother {
namespace xboard {

SoapTemplateMgr::SoapTemplateMgr() {
  m_inputTemplate = std::make_shared<SoapTemplate>();
  m_outputTemplate = std::make_shared<SoapTemplate>();
}

SoapTemplateMgr::SoapTemplateMgr(const std::string& wsdlPath) : m_wsdlPath(wsdlPath) {
  m_inputTemplate = std::make_shared<SoapTemplate>();
  m_outputTemplate = std::make_shared<SoapTemplate>();
}

//从wsdl加载报文模板
bool SoapTemplateMgr::UpdateFromWSDL() {
  if (access(m_wsdlPath.c_str(), F_OK) != F_OK) {
    Error("bnorth: wsdl file {} not found!", m_wsdlPath);
    return false;
  }
  TemplateBuilder builder;
  if (builder.Build(m_wsdlPath)) {
    return m_inputTemplate->Parse(builder.GetInputTemplate()) && m_outputTemplate->Parse(builder.GetOutputTemplate());
  }
  Error("bnorth: parse wsdl file {} failed, use default template", m_wsdlPath);
  //默认模板
  std::string requestxml =
      "<?xml version=\"1.0\" encoding=\"utf-8\"?><soap:Envelope "
      "xmlns:soap=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "xmlns:soapenc=\"http://schemas.xmlsoap.org/soap/encoding/\" xmlns:tns=\"http://SUService.chinatelecom.com\" "
      "xmlns:types=\"http://SUService.chinatelecom.com/encodedTypes\" "
      "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      "xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\"><soap:Body "
      "soap:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><tns:invoke><xmlData "
      "xsi:type=\"xsd:string\"></xmlData></tns:invoke></soap:Body></soap:Envelope>";
  std::string responseXML =
      "<?xml version=\"1.0\" encoding=\"utf-8\"?><soap:Envelope "
      "xmlns:soap=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "xmlns:soapenc=\"http://schemas.xmlsoap.org/soap/encoding/\" xmlns:tns=\"http://SUService.chinatelecom.com\" "
      "xmlns:types=\"http://SUService.chinatelecom.com/encodedTypes\" "
      "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
      "xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\"><soap:Body "
      "soap:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><tns:invoke><invokeReturn "
      "xsi:type=\"xsd:string\"></invokeReturn></tns:invoke></soap:Body></soap:Envelope>";
  return m_inputTemplate->Parse(requestxml) && m_outputTemplate->Parse(responseXML);
}

void SoapTemplateMgr::GetSourceTemplate(std::string& inTemp, std::string& outTemp) {
  inTemp = m_inputTemplate->GetSourceTemplate();
  outTemp = m_outputTemplate->GetSourceTemplate();
}

//传入原文
bool SoapTemplateMgr::UpdateTemplate(const std::string& inTemp, const std::string& outTemp) {
  return m_inputTemplate->Parse(inTemp) && m_outputTemplate->Parse(outTemp);
}

}  // namespace xboard
}  // namespace xbrother
