#include "b_storage_mgr.h"

#include <unistd.h>

#include "b_storage_db_helper.h"
#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
StorageMgr::StorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath, const string &SUID)
    : m_dbCfgPath(dbCfgPath), m_fileCfgPath(fileCfgPath), m_SUID(SUID) {
  m_started = true;
}
StorageMgr::~StorageMgr() {
  if (m_timerThread.joinable()) m_timerThread.join();
}

int StorageMgr::Clear() {
  m_reid2Storage.clear();  //共济系统的reid对应存储器
  m_started = false;
  if (m_timerThread.joinable()) m_timerThread.join();
  return SUCCESS_X;
}

int StorageMgr::Init() {
  // std::string strPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/dbs/sqlite/sqlite.db";
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  // StorageOptionDBHelper::GetInstance()->Init(m_dbCfgPath);
  std::thread timer_tm(&StorageMgr::TimerLoop, this);
  pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
  m_timerThread.swap(timer_tm);
  return SUCCESS_X;
}

int StorageMgr::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) { return SUCCESS_X; }

int StorageMgr::TimerLoop() {
  while (m_started) {
    std::lock_guard<std::mutex> lock(m_mutexRule);
    for (auto &handle : m_reid2Storage) {
      handle.second->Check();
    }
    CheckNewDay();
    usleep(1000);
  }
  return SUCCESS_X;
}
int StorageMgr::CheckNewDay() {
  if (xbrother::util::IsNewDay(m_date)) {
    /*auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
    m_filePath = "/home/xbrother/tmpData/Spot/" + m_date;*/
    UpdateFilePath();
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateFilePath() { return SUCCESS_X; }

std::string StorageMgr::GetHistoryDataPath() { return m_filePath; }

IBStorage *StorageMgr::CreateStorage(const std::string &rule) {
  StorageRule objRule;
  StorageDataConvert::Json2Storage(rule, objRule);
  CTCCFactory ctccFactory;
  IBStorage *stoageHandle{nullptr};
  if (objRule.absoluteVal > 0.f && objRule.percentVal > 0.f) {
    stoageHandle = ctccFactory.CreateMultiple();
  } else if (objRule.absoluteVal > 0.f) {
    stoageHandle = ctccFactory.CreateAbsolute();
  } else if (objRule.percentVal > 0.f) {
    stoageHandle = ctccFactory.CreatePrecent();
  } else if (objRule.intervalVal > 0.f) {
    stoageHandle = ctccFactory.CreateInterval();
  }
  if (stoageHandle) {
    stoageHandle->Unmarshal(rule);
    stoageHandle->Init("xml");
  }
  return stoageHandle;
}

int StorageMgr::GetRuleFormDB() {
  StrStorageRuleMap ruleMap;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetAllStorage(ruleMap);

  for (auto &rule : ruleMap) {
    IBStorage *stoageHandle = CreateStorage(rule.second);
    if (stoageHandle) m_reid2Storage[rule.first] = stoageHandle;
  }

  return SUCCESS_X;
}

IBStorage *StorageMgr::GetStorageHandle(const std::string &strReid) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  auto it = m_reid2Storage.find(strReid);
  return it != m_reid2Storage.end() ? it->second : nullptr;
}

int StorageMgr::AddStorageRule(const std::string &reId, const std::string &rule) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->AddStorage(reId, rule);
  IBStorage *stoageHandle = CreateStorage(rule);
  if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  /*auto it = m_reid2Storage.find(reId);
  if (it == m_reid2Storage.end()) {
    IBStorage *stoageHandle = CreateStorage(rule);
    if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  } else {
  }*/
  return SUCCESS_X;
}

int StorageMgr::DelStorageRule(const std::string &reId) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelStorage(reId);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    m_reid2Storage.erase(it);
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateStorageRule(const std::string &reId, const std::string &rule) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->UpdateStorage(reId, rule);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    IBStorage *stoageHandle = CreateStorage(rule);
    if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  }
  return SUCCESS_X;
}

int StorageMgr::GetStorageRule(const std::string &reId, std::string &rule) {
  if (reId.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetStorage(reId, rule);
  return SUCCESS_X;
}

int StorageMgr::GetAllStorageRule(StrStorageRuleMap &allRule) {
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetAllStorage(allRule);
  return SUCCESS_X;
}

int StorageMgr::RemoveAllStorageRule() {
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelAll();
  return SUCCESS_X;
}

int StorageMgr::SetStorageRuleData(const std::string &id, const ResourceData &data) {
  StorageRule storageRule;
  std::string strRule;
  StorageDataConvert::ResourceData2StorageRule(data, storageRule);
  StorageDataConvert::Storage2Json(storageRule, strRule);

  return AddStorageRule(data.resourceID, strRule);
}

int StorageMgr::UpdateSUID(const std::string &SUID) {
  m_SUID = SUID;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother