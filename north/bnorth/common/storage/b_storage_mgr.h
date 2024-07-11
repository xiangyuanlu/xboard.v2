
#pragma once

#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "b_storage.h"
#include "b_storage_data_convert.h"
#include "b_storage_factory.h"
#include "resource/resource_mgr.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
using StrStorageRuleMap = std::unordered_map<std::string, std::string>;
// using DeviceList = std::vector<std::string>;
class StorageMgr {
 public:
  StorageMgr() = default;
  StorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath);
  ~StorageMgr();

  virtual int Init(const std::string &SUID);

  int GetRuleFormDB();
  virtual std::shared_ptr<IBStorage> CreateStorage(const std::string &rule);
  std::shared_ptr<IBStorage> GetStorageHandle(const std::string &strReid);

  int BatchAddStorage(const std::string &ruleMap);
  int AddStorageRule(const std::string &reId, const std::string &rule);
  int DelStorageRule(const std::string &reId);
  int UpdateStorageRule(const std::string &reId, const std::string &rule);
  int GetStorageRule(const std::string &reId, std::string &rule);
  int GetAllStorageRule(StrStorageRuleMap &allRule);
  int RemoveAllStorageRule();
  int TimerLoop();
  int SetStorageRuleData(const std::string &id, const std::string &rule);
  virtual int UpdateSUID(const std::string &SUID);
  virtual int UpdateFilePath();
  virtual int SaveEvent(const BaseData &data);
  virtual std::string GetHistoryDataPath();

  int Clear();
  int ResetResource();

 private:
  int CheckNewDay();

 protected:
  std::unordered_map<std::string, std::shared_ptr<IBStorage>> m_reid2Storage;  //共济系统的reid对应存储器
  bool m_started;
  std::mutex m_mutexRule;
  std::thread m_timerThread;  // 定时器线程
  std::string m_dbCfgPath;
  std::string m_fileCfgPath;
  std::string m_SUID;
  std::string m_date;
  std::string m_filePath;
};

}  // namespace xboard
}  // namespace xbrother