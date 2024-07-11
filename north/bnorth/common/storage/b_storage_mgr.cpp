#include "b_storage_mgr.h"

#include <unistd.h>

#include "b_storage_db_helper.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"
namespace xbrother {
namespace xboard {

StorageMgr::StorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath)
    : m_dbCfgPath(dbCfgPath), m_fileCfgPath(fileCfgPath), m_SUID("") {
  m_started = true;
}

StorageMgr::~StorageMgr() {
  m_reid2Storage.clear();
  if (m_timerThread.joinable()) m_timerThread.join();
}

int StorageMgr::Clear() {
  m_started = false;
  if (m_timerThread.joinable()) m_timerThread.join();
  std::lock_guard<std::mutex> lock(m_mutexRule);
  m_reid2Storage.clear();
  return SUCCESS_X;
}

int StorageMgr::ResetResource() {
  m_reid2Storage.clear();
  Info("bnorth:Clear Storage Success");
  return SUCCESS_X;
}

int StorageMgr::Init(const std::string &SUID) {
  m_SUID = SUID;
  Info("bnorth:StorageMgr Init");
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  std::thread timer_tm(&StorageMgr::TimerLoop, this);
  pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
  m_timerThread.swap(timer_tm);
  return SUCCESS_X;
}

int StorageMgr::TimerLoop() {
  while (m_started) {
    for (auto &handle : m_reid2Storage) {
      if (handle.second) handle.second->Check();
    }
    CheckNewDay();
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }
  return SUCCESS_X;
}
int StorageMgr::CheckNewDay() {
  if (xbrother::util::IsNewDay(m_date)) {
    auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
    UpdateFilePath();
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateFilePath() { return SUCCESS_X; }
int StorageMgr::SaveEvent(const BaseData &data) { return SUCCESS_X; }

std::string StorageMgr::GetHistoryDataPath() { return m_filePath; }

std::shared_ptr<IBStorage> StorageMgr::CreateStorage(const std::string &rule) { return nullptr; }

int StorageMgr::GetRuleFormDB() {
  StrStorageRuleMap ruleMap;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetAllStorage(ruleMap);

  for (auto &rule : ruleMap) {
    auto stoageHandle = CreateStorage(rule.second);
    if (stoageHandle) m_reid2Storage[rule.first] = stoageHandle;
  }

  return SUCCESS_X;
}

std::shared_ptr<IBStorage> StorageMgr::GetStorageHandle(const std::string &strReid) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  auto it = m_reid2Storage.find(strReid);
  return it != m_reid2Storage.end() ? it->second : nullptr;
}

int StorageMgr::AddStorageRule(const std::string &reId, const std::string &rule) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->AddStorage(reId, rule);
  auto stoageHandle = CreateStorage(rule);
  if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  return SUCCESS_X;
}

int StorageMgr::BatchAddStorage(const std::string &ruleMap) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (ruleMap.empty()) return PARAMS_ERROR;
  nlohmann::json jsRuleMap = nlohmann::json::parse(ruleMap);
  if (jsRuleMap.is_discarded()) {
    return PARAMS_ERROR;
  }
  for (auto &ruleJs : jsRuleMap) {
    std::string strID = ruleJs["reId"];
    std::string strRule = ruleJs["rule"];
    auto stoageHandle = CreateStorage(strRule);
    if (stoageHandle) m_reid2Storage[strID] = stoageHandle;
  }

  return SUCCESS_X;
}

int StorageMgr::DelStorageRule(const std::string &reId) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty()) return PARAMS_ERROR;
  // StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelStorage(reId);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    // delete it->second;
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
    auto stoageHandle = CreateStorage(rule);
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

int StorageMgr::SetStorageRuleData(const std::string &id, const std::string &rule) {
  // StorageRule storageRule;
  // std::string strRule;
  // StorageDataConvert::ResourceData2StorageRule(data, storageRule);
  // StorageDataConvert::Storage2Json(storageRule, strRule);

  return AddStorageRule(id, rule);
}

int StorageMgr::UpdateSUID(const std::string &SUID) {
  m_SUID = SUID;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother