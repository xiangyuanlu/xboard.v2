#include "b_storage_abstract.h"

#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BStorageByAbstract::BStorageByAbstract() {}
BStorageByAbstract::~BStorageByAbstract() {}

int BStorageByAbstract::Init(const std::string& type) {
  // if (type == "scv" || type == "txt")
  //   m_file = std::make_shared<BFileCsv>();
  // else if (type == "xml")
  //   m_file = std::make_shared<BFileXml>();

  // auto strTmpDate = xbrother::util::GetDateFileName();
  // m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  // m_path = "/home/xbrother/tmpData/Spot/" + m_date;

  // m_file->Init(m_path);
  return SUCCESS_X;
}

int BStorageByAbstract::Unmarshal(const std::string& rule) {
  StorageDataConvert::Json2Storage(rule, m_rule);
  return SUCCESS_X;
}

int BStorageByAbstract::Storage(const SpotValue& spot) { return SUCCESS_X; }

int BStorageByAbstract::Check() {
  /*if (xbrother::util::IsNewDay(m_date)) {
    auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
    m_path = "/home/xbrother/tmpData/Spot/" + m_date;
    // m_file->Reset(m_path);
  }*/
  return SUCCESS_X;
}

int BStorageByAbstract::SetParam(const std::string& type, const std::string& param) {
  //
  if (type == "GUID") {
    m_SUID = param;
    // m_file->SetParam(type, param);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother