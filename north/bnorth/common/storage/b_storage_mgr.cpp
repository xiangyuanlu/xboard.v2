#include "b_storage_mgr.h"

#include <unistd.h>

#include "b_storage_db_helper.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {
StorageMgr::StorageMgr() {
  std::string strPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/dbs/sqlite/sqlite.db";
  StorageOptionDBHelper::GetInstance()->Init(strPath);
  std::thread timer_tm(&StorageMgr::TimerLoop, this);
  pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
  m_timerThread.swap(timer_tm);
  m_started = true;
}
StorageMgr::~StorageMgr() {
  m_started = false;
  m_timerThread.join();
}

int StorageMgr::TimerLoop() {
  while (m_started) {
    for (auto &handle : m_reid2Storage) {
      handle.second->Check();
    }
    usleep(1000);
  }
  return SUCCESS_X;
}

IBStorage *StorageMgr::CreateStorage(const std::string &rule) {
  StorageRule objRule;
  StorageDataConvert::Json2Storage(rule, objRule);
  CTCFactory ctcFactory;
  IBStorage *stoageHandle{nullptr};
  if (objRule.absoluteVal > 0.f && objRule.percentVal > 0.f) {
    stoageHandle = ctcFactory.CreateMultiple();
  } else if (objRule.absoluteVal > 0.f) {
    stoageHandle = ctcFactory.CreateAbsolute();
  } else if (objRule.percentVal > 0.f) {
    stoageHandle = ctcFactory.CreatePrecent();
  } else if (objRule.intervalVal > 0.f) {
    stoageHandle = ctcFactory.CreateInterval();
  }
  if (stoageHandle) {
    stoageHandle->Unmarshal(rule);
    stoageHandle->Init("xml");
  }
  return stoageHandle;
}

int StorageMgr::GetRuleFormDB() {
  StrStorageRuleMap ruleMap;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetAllStorage(ruleMap);

  for (auto &rule : ruleMap) {
    IBStorage *stoageHandle = CreateStorage(rule.second);
    if (stoageHandle) m_reid2Storage[rule.first] = stoageHandle;
  }

  return SUCCESS_X;
}

IBStorage *StorageMgr::GetStorageHandle(const std::string &strReid) {
  auto it = m_reid2Storage.find(strReid);
  return it != m_reid2Storage.end() ? it->second : nullptr;
}

int StorageMgr::AddStorageRule(const std::string &reId, const std::string &rule) {
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->AddStorage(reId, rule);
  auto it = m_reid2Storage.find(reId);
  if (it == m_reid2Storage.end()) {
    IBStorage *stoageHandle = CreateStorage(rule);
    if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  }
  return SUCCESS_X;
}

int StorageMgr::DelStorageRule(const std::string &reId) {
  if (reId.empty()) return PARAMS_ERROR;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelStorage(reId);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    m_reid2Storage.erase(it);
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateStorageRule(const std::string &reId, const std::string &rule) {
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->UpdateStorage(reId, rule);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    IBStorage *stoageHandle = CreateStorage(rule);
    if (stoageHandle) m_reid2Storage[reId] = stoageHandle;
  }
  return SUCCESS_X;
}

int StorageMgr::GetStorageRule(const std::string &reId, std::string &rule) {
  if (reId.empty()) return PARAMS_ERROR;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetStorage(reId, rule);
  return SUCCESS_X;
}

int StorageMgr::GetAllStorageRule(StrStorageRuleMap &allRule) {
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->GetAllStorage(allRule);
  return SUCCESS_X;
}

int StorageMgr::RemoveAllStorageRule() {
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelAll();
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother