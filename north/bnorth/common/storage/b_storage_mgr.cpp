#include "b_storage_mgr.h"

#include <unistd.h>

#include "b_storage_db_helper.h"
#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
StorageMgr::StorageMgr(const std::string &path, const string &SUID) : m_dbPath(path), m_SUID(SUID) {
  // std::string strPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/dbs/sqlite/sqlite.db";
  StorageOptionDBHelper::GetInstance()->Init(path);
  std::thread timer_tm(&StorageMgr::TimerLoop, this);
  pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
  m_timerThread.swap(timer_tm);
  m_started = true;

  // ResourceMgr::GetInstance()->RegisterParseNotic("StorageResource",
  //                                                std::bind(&StorageMgr::ParseRule, this, std::placeholders::_1));
}
StorageMgr::~StorageMgr() {
  m_started = false;
  m_timerThread.join();
}

int StorageMgr::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) {
  /*if (deviceSpots.thirdDid.empty() || deviceSpots.spotProxys.empty()) {
    return SUCCESS_X;
  }
  auto resourceIndexs = ResourceMgr::GetInstance()->GetResourceIndex().GetSourceIndexs();
  auto itDeviceId = resourceIndexs.find(StorageAttributeLabel::THIRDD_ID);
  auto itSpid = resourceIndexs.find(StorageAttributeLabel::SPID);
  auto itReid = resourceIndexs.find(StorageAttributeLabel::RESOURCE_ID);
  auto itSPName = resourceIndexs.find(StorageAttributeLabel::SPNAME);
  auto itNiceName = resourceIndexs.find(StorageAttributeLabel::SPNICENAME);

  auto itOptionId = resourceIndexs.find(StorageAttributeLabel::OPTION_ID);
  auto itPeriod = resourceIndexs.find(StorageAttributeLabel::PERIOD);
  auto itAbsoluteVal = resourceIndexs.find(StorageAttributeLabel::ABSOLUTEVAL);
  auto itRelativeVal = resourceIndexs.find(StorageAttributeLabel::RELATIVEVAL);
  auto itSPType = resourceIndexs.find(StorageAttributeLabel::SPType);
  if (itDeviceId == resourceIndexs.end() || itSpid == resourceIndexs.end() || itReid == resourceIndexs.end() ||
      itSPName == resourceIndexs.end() || itNiceName == resourceIndexs.end() || itOptionId == resourceIndexs.end() ||
      itPeriod == resourceIndexs.end() || itAbsoluteVal == resourceIndexs.end() ||
      itRelativeVal == resourceIndexs.end() || itSPType == resourceIndexs.end()) {
    return SUCCESS_X;
  }
  // m_devices.insert(deviceSpots.thirdDid);

  auto rowDataIt = deviceSpots.spotProxys.begin();
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    StorageRuleData resourceData;
    auto ruleData = rowDataIt->second.spotData;

    resourceData.deviceID = ruleData[itDeviceId->second];
    resourceData.SPID = ruleData[itSpid->second];
    resourceData.resourceID = ruleData[itReid->second];
    resourceData.SPName = ruleData[itSPName->second];
    resourceData.SpNiceName = ruleData[itNiceName->second];
    resourceData.optionID = ruleData[itOptionId->second];
    resourceData.period = ruleData[itPeriod->second];
    resourceData.absoluteVal = ruleData[itAbsoluteVal->second];
    resourceData.relativeVal = ruleData[itRelativeVal->second];
    resourceData.SPType = ruleData[itSPType->second];

    auto id = resourceData.deviceID + "-" + resourceData.SPID;
    // m_mapResource[id] = resourceData;
    rowDataIt++;

    if (resourceData.period.empty() && resourceData.absoluteVal.empty() && resourceData.relativeVal.empty()) continue;

    StorageRule rule;
    rule.SUID = m_SUID;
    rule.reId = resourceData.resourceID;
    rule.ruleId = resourceData.deviceID + "-" + resourceData.SPID;
    rule.absoluteVal = atof(resourceData.absoluteVal.c_str());
    rule.intervalVal = atof(resourceData.period.c_str());
    rule.percentVal = atof(resourceData.relativeVal.c_str());
    rule.storageReftime = "";
    rule.type = atoi(resourceData.SPType.c_str());
    rule.SPID = resourceData.SPID;
    rule.SPName = resourceData.SPName;
    rule.deviceId = resourceData.deviceID;
     std::string strRule;
    StorageDataConvert::Storage2Json(rule, strRule);
    AddStorageRule(rule.reId, strRule);
  }*/

  return SUCCESS_X;
}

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
    auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
    m_filePath = "/home/xbrother/tmpData/Spot/" + m_date;
    UpdateFilePath();
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateFilePath() { return SUCCESS_X; }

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
  std::lock_guard<std::mutex> lock(m_mutexRule);
  auto it = m_reid2Storage.find(strReid);
  return it != m_reid2Storage.end() ? it->second : nullptr;
}

int StorageMgr::AddStorageRule(const std::string &reId, const std::string &rule) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  if (reId.empty() || rule.empty()) return PARAMS_ERROR;
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->AddStorage(reId, rule);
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
  StorageOptionDBHelper::GetInstance()->GetOptionDB()->DelStorage(reId);
  auto it = m_reid2Storage.find(reId);
  if (it != m_reid2Storage.end()) {
    m_reid2Storage.erase(it);
  }
  return SUCCESS_X;
}

int StorageMgr::UpdateStorageRule(const std::string &reId, const std::string &rule) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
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

int StorageMgr::SetStorageRuleData(const std::string &id, const ResourceData &data) {
  StorageRule storageRule;
  std::string strRule;
  StorageDataConvert::ResourceData2StorageRule(data, storageRule);
  StorageDataConvert::Storage2Json(storageRule, strRule);
  AddStorageRule(data.resourceID, strRule);
  return SUCCESS_X;
}

int StorageMgr::UpdateSUID(const std::string &SUID) {
  m_SUID = SUID;
  // for (auto &[key, handle] : m_reid2Storage) {
  //   handle->SetParam("GUID", SUID);
  // }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother