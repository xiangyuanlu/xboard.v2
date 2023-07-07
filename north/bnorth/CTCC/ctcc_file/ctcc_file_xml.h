#pragma once
#include <mutex>
#include <string>

#include "file/b_file_xml.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

class CTCCFileXml : public BFileXml {
 public:
  // CTCCFileXml();
  // ~CTCCFileXml();
  static CTCCFileXml& GetInstance() {
    static CTCCFileXml instance;
    return instance;
  }

  int Init(const std::string& path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset(const std::string& path) override;

  int SetParam(const std::string& type, const std::string& param) override;

  std::string GetBasePath() { return m_basePath; }

 private:
  CTCCFileXml();
  ~CTCCFileXml();
  int UpdateGUID(const std::string& SUID);
  bool ParseParam(const std::string& path);
  void RemoveExpireDir();
  std::vector<std::string> GetFileNameFromPath(const std::string& path);
  void SaveConf2File(const std::string filePath, const std::string savePath);

  void CreateDocTitle(rapidxml::xml_document<>& doc, rapidxml::xml_node<>* deviceList);

 private:
  std::string m_SUID;
  rapidxml::xml_document<> m_docHistory;
  rapidxml::xml_document<> m_docHis;
  rapidxml::xml_node<>* m_deviceListHistory;
  rapidxml::xml_node<>* m_deviceListHis;
  std::string m_strHistoryFile;
  std::string m_strHisFile;
  int m_historyIndex;
  int m_hisIndex;
  std::string m_basePath{};
  std::string m_filePath{};
  std::string m_date{};
  std::mutex m_mutexHis;
  std::mutex m_mutexHistory;
  int m_interval;
  int m_saveSize;
  int m_splitSize;
  int m_expire;

  int m_HisSaveCount;
  int m_HisSplitCount;
  int m_HistorySaveCount;
  int m_HistorySplitCount;
};
}  // namespace xboard
}  // namespace xbrother