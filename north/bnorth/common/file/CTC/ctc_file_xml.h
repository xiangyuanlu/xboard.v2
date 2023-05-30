#pragma once
#include <string>

#include "../b_file_xml.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class CTCFileXml : public BFileXml {
 public:
  CTCFileXml();
  ~CTCFileXml();

  int Init(const std::string path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset() override;

 private:
  rapidxml::xml_document<> m_docHistory;
  rapidxml::xml_document<> m_docHis;
  rapidxml::xml_node<>* m_deviceListHistory;
  rapidxml::xml_node<>* m_deviceListHis;
  std::string m_strHistoryFile;
  std::string m_strHisFile;
  int m_historyIndex;
  int m_hisIndex;
};
}  // namespace xboard
}  // namespace xbrother