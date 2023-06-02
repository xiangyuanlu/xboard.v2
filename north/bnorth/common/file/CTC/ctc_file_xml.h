#pragma once
#include <mutex>
#include <string>

#include "../b_file_xml.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class CTCFileXml : public BFileXml {
 public:
  // CTCFileXml();
  // ~CTCFileXml();
  static CTCFileXml& GetInstance() {
    static CTCFileXml instance;
    return instance;
  }

  int Init(const std::string path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset(const std::string& path) override;

  int SetParam(const std::string& type, const std::string& param) override;

 private:
  CTCFileXml();
  ~CTCFileXml();
  int UpdateGUID(const std::string& GUID);

 private:
  rapidxml::xml_document<> m_docHistory;
  rapidxml::xml_document<> m_docHis;
  rapidxml::xml_node<>* m_deviceListHistory;
  rapidxml::xml_node<>* m_deviceListHis;
  std::string m_strHistoryFile;
  std::string m_strHisFile;
  int m_historyIndex;
  int m_hisIndex;
  std::string m_filePath{};
  std::mutex m_mutexHis;
  std::mutex m_mutexHistory;
};
}  // namespace xboard
}  // namespace xbrother