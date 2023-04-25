//管理一组报文模板

#pragma once
#include "soap_template.h"

namespace xbrother {
namespace xboard {

using SoapTemplatePair =
    std::pair<std::shared_ptr<SoapTemplate>, std::shared_ptr<SoapTemplate>>;

class TemplateManager {
 public:
  TemplateManager();
  ~TemplateManager();

  bool InitTemplatePair(const std::string& inTempPath,
                        const std::string& outTempPath);

  bool UpdateTemplatePair(const std::string& inTemp,
                          const std::string& outTemp);

  SoapTemplatePair GetTemplatePair();

 private:
  SoapTemplate m_inputTemp;
  SoapTemplate m_outputTemp;
};

}  // namespace xboard
}  // namespace xbrother