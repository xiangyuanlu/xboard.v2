//原则上每个服务端、客户端都维护一组模板

#pragma once
#include "soap_template.h"

namespace xbrother {
namespace xboard {

//管理一组模板
class SoapTemplateMgr {
 public:
  SoapTemplateMgr();
  SoapTemplateMgr(const std::string& wsdlPath);
  SoapTemplateMgr(const SoapTemplateMgr&) = delete;

  bool UpdateFromWSDL();
  inline void SetWsdlPath(const std::string& wsdlPath) { m_wsdlPath = wsdlPath; }
  inline std::string GetWsdlPath() { return m_wsdlPath; }

  bool UpdateTemplate(const std::string& inTemp, const std::string& outTemp);

  void GetSourceTemplate(std::string& inTemp, std::string& outTemp);

  inline std::shared_ptr<SoapTemplate> GetInputTemplate() { return m_inputTemplate; }
  inline std::shared_ptr<SoapTemplate> GetOutputTemplate() { return m_outputTemplate; }

 private:
  std::string m_wsdlPath;
  std::shared_ptr<SoapTemplate> m_inputTemplate;
  std::shared_ptr<SoapTemplate> m_outputTemplate;
};

}  // namespace xboard
}  // namespace xbrother