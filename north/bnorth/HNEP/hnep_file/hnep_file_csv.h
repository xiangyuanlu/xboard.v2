#pragma once
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "file/b_file_csv.h"

namespace xbrother {
namespace xboard {

class HEEPEventData : public BaseData {
 public:
  std::string SeriaNo;
  std::string ID;
  std::string NMAlarmID;
  std::string AlarmTime;
  std::string AlarmLevel;
  std::string AlarmFlag;
  std::string AlarmDesc;
  std::string EventValue;
  std::string SignalNumber;
  std::string AlarmRemark;
};

class HEEPHistoryData : public BaseData {
 public:
  std::string Time;
  std::string SingalID;
  std::string SingalNumber;
  std::string SignalDesc;
  std::string SignalType;
  std::string Value;
};

struct CSVFileConf {
  int fileIndex;              //当前文件索引
  size_t curSize;                //当前文件+缓存大小
  int insertIndex;            //但前插入索引
  std::string filePath;       //文件基础路径
  std::string curFile;        //当前文件名
  std::ostringstream buffer;  //缓存数据
};

struct SaveFileConf {
  int interval;
  int saveSize;
  int splitSize;
  int expire;
  std::string basePath;
};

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

 private:
  std::string m_date;
  std::string m_SUID;
  SaveFileConf m_saveFileCfg;
  CSVFileConf m_alarmFileCfg;
  CSVFileConf m_historyFileCfg;
};
}  // namespace xboard
}  // namespace xbrother