#pragma once
#include "hnep_file_conf.h"

namespace xbrother {
namespace xboard {

class HNEPFileCsv : public BFileCsv {
 public:
  static HNEPFileCsv& GetInstance() {
    static HNEPFileCsv instance;
    return instance;
  }

  int Init(const std::string& path, const std::string& SUID = "") override;

  int SaveHistory(const std::string& path, const BaseData& data) override;

  int SaveHis(const std::string& path, const BaseData& data) override;

  int Reset(const std::string& path) override;

  int SetParam(const std::string& type, const std::string& param) override;

  int SaveEvent(const std::string& path, const BaseData& data);

  std::string GetBasePath() { return m_saveFileCfg.basePath; }

 private:
  HNEPFileCsv() = default;
  ~HNEPFileCsv() = default;
  int UpdateGUID(const std::string& SUID);
  bool ParseParam(const std::string& path);
  void RemoveExpireDir();
  std::vector<std::string> GetFileNameFromPath(const std::string& path);
  void SaveConf2File(const std::string filePath, const std::string savePath);
  void InitFileParam();

 private:
  std::string m_date;
  std::string m_SUID;
  SaveFileConf m_saveFileCfg;
  CSVFileConf m_alarmFileCfg;
  CSVFileConf m_historyFileCfg;
  std::mutex m_mutexEvent;
  std::mutex m_mutexHistory;
};
}  // namespace xboard
}  // namespace xbrother