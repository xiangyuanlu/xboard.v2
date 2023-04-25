#include "template_builder.h"

namespace xbrother {
namespace xboard {

TemplateBuilder::TemplateBuilder(const std::string& wsdlPath)
    : m_inputNode(nullptr), m_outputNode(nullptr) {
  m_helper.ParseFile(wsdlPath);
}

bool TemplateBuilder::Build(const std::string& operName) {
  m_success = BuildEnvelope() && BuildHeader() && BuildBody();
  if (!m_success) return false;
  CopyChildren();
  m_success = BuildMessagePart();
  return m_success;
}

bool TemplateBuilder::GetTemplate(PingpongTemplate& templates) {
  return m_success && templates.first.Parse(m_inputDoc) &&
         templates.second.Parse(m_outputDoc);
}

bool TemplateBuilder::BuildEnvelope() {}

bool TemplateBuilder::BuildHeader() {}

bool TemplateBuilder::BuildBody() {}

void TemplateBuilder::CopyChildren() {}

bool TemplateBuilder::BuildMessagePart() {}

}  // namespace xboard
}  // namespace xbrother
