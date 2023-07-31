#pragma once
#include <mutex>
#include <string>

#include "file/b_file_csv.h"

namespace xbrother {
namespace xboard {

class HNEPFileCsv : public BFileCsv {
 public:
  // CTCCFileXml();
  // ~CTCCFileXml();
  static HNEPFileCsv& GetInstance() {
    static HNEPFileCsv instance;
    return instance;
  }

  int Init(const std::string& path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset(const std::string& path) override;

  int SetParam(const std::string& type, const std::string& param) override;

 private:
  HNEPFileCsv() = default;
  ~HNEPFileCsv() = default;
  int UpdateGUID(const std::string& SUID);
  bool ParseParam(const std::string& path);
  void RemoveExpireDir();
  std::vector<std::string> GetFileNameFromPath(const std::string& path);
  void SaveConf2File(const std::string filePath, const std::string savePath);

 private:
  int m_interval;
  int m_saveSize;
  int m_splitSize;
  int m_expire;
  std::string m_basePath;
  std::string m_filePath;
  std::string m_date;
  std::string m_SUID;
};
}  // namespace xboard
}  // namespace xbrother