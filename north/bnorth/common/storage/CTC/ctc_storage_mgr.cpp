#include "ctc_storage_mgr.h"

#include <unistd.h>

#include "file/CTC/ctc_file_xml.h"
#include "pkg/error/error_code.h"
#include "pkg/util/system/system.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {
CTCStorageMgr::CTCStorageMgr(const std::string &path, const string &SUID) : StorageMgr(path, SUID) { Init(); }
CTCStorageMgr::~CTCStorageMgr() {}

int CTCStorageMgr::Init() {
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_filePath = "/home/xbrother/tmpData/Spot/" + m_date;

  return CTCFileXml::GetInstance().Init(m_filePath, m_SUID);
}

IBStorage *CTCStorageMgr::CreateStorage(const std::string &rule) {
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

int CTCStorageMgr::UpdateFilePath() {
  CTCFileXml::GetInstance().Reset(m_filePath);
  return SUCCESS_X;
}

int CTCStorageMgr::UpdateSUID(const std::string &SUID) {
  m_SUID = SUID;
  CTCFileXml::GetInstance().SetParam("GUID", SUID);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother