#include "ctcc_storage_mgr.h"

#include <unistd.h>

#include "../ctcc_file/ctcc_file_xml.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
CTCCStorageMgr::CTCCStorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath, const string &SUID)
    : StorageMgr(dbCfgPath, fileCfgPath, SUID) {}
CTCCStorageMgr::~CTCCStorageMgr() {}

int CTCCStorageMgr::Init() {
  int ret;
  ret = StorageMgr::Init();
  ret = CTCCFileXml::GetInstance().Init(m_fileCfgPath, m_SUID);
  return ret;
}

std::shared_ptr<IBStorage> CTCCStorageMgr::CreateStorage(const std::string &rule) {
  StorageRule objRule;
  StorageDataConvert::Json2Storage(rule, objRule);
  CTCCFactory ctccFactory;
  std::shared_ptr<IBStorage> stoageHandle{nullptr};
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

int CTCCStorageMgr::UpdateFilePath() {
  CTCCFileXml::GetInstance().Reset(m_filePath);
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  return SUCCESS_X;
}

int CTCCStorageMgr::UpdateSUID(const std::string &SUID) {
  m_SUID = SUID;
  CTCCFileXml::GetInstance().SetParam("GUID", SUID);
  return SUCCESS_X;
}

std::string CTCCStorageMgr::GetHistoryDataPath() { return CTCCFileXml::GetInstance().GetBasePath(); }

}  // namespace xboard
}  // namespace xbrother