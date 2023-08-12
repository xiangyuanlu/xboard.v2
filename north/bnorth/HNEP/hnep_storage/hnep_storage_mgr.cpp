#include "hnep_storage_mgr.h"

#include <unistd.h>

#include "../hnep_file/hnep_file_csv.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
HNEPStorageMgr::HNEPStorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath, const string &SUID)
    : StorageMgr(dbCfgPath, fileCfgPath, SUID) {}
HNEPStorageMgr::~HNEPStorageMgr() {}

int HNEPStorageMgr::Init() {
  StorageMgr::Init();
  return HNEPFileCsv::GetInstance().Init(m_fileCfgPath, m_SUID);
}

std::shared_ptr<IBStorage> HNEPStorageMgr::CreateStorage(const std::string &rule) {
  BStorageRule objRule;
  StorageDataConvert::Json2BStorageRule(rule, objRule);
  HNEPFactory hnepFactory;
  std::shared_ptr<IBStorage> stoageHandle{nullptr};
  if (objRule.absoluteVal > 0.f && objRule.percentVal > 0.f) {
    stoageHandle = hnepFactory.CreateMultiple();
  } else if (objRule.absoluteVal > 0.f) {
    stoageHandle = hnepFactory.CreateAbsolute();
  } else if (objRule.percentVal > 0.f) {
    stoageHandle = hnepFactory.CreatePrecent();
  } else if (objRule.intervalVal > 0.f) {
    stoageHandle = hnepFactory.CreateInterval();
  }
  if (stoageHandle) {
    stoageHandle->Unmarshal(rule);
    stoageHandle->Init("csv");
  }
  return stoageHandle;
}

int HNEPStorageMgr::UpdateFilePath() { return HNEPFileCsv::GetInstance().Reset(m_filePath); }

int HNEPStorageMgr::UpdateSUID(const std::string &SUID) {
  StorageMgr::UpdateSUID(SUID);
  return HNEPFileCsv::GetInstance().SetParam("GUID", SUID);
}

std::string HNEPStorageMgr::GetHistoryDataPath() { return HNEPFileCsv::GetInstance().GetBasePath(); }

int HNEPStorageMgr::SaveEvent(const BaseData &data) { return HNEPFileCsv::GetInstance().SaveEvent("", data); }

}  // namespace xboard
}  // namespace xbrother