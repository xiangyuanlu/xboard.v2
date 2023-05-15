#include "ctc_storage_absolute.h"

#include "file/CTC/ctc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCStorageByAbsolute::CTCStorageByAbsolute() {}
CTCStorageByAbsolute::~CTCStorageByAbsolute() {}

int CTCStorageByAbsolute::Init(const std::string& type) {
  if (type == "scv" || type == "txt")
    m_file = std::make_shared<BFileCsv>();
  else if (type == "xml")
    m_file = std::make_shared<CTCFileXml>();

  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_path = "/home/xbrother/tmpHistory/" + m_date;

  m_file->Init(m_path);

  return SUCCESS_X;
}

// int CTCStorageByAbsolute::Unmarshal(const std::string& rule) {
//   StorageDataConvert::Json2Storage(rule, m_rule);
//   return SUCCESS_X;
// }

int CTCStorageByAbsolute::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if (abs(curVal - lastVal) >= m_rule.absoluteVal) {
    TelcomHisData data;
    data.spid = spot.resource_id;
    data.deviceID = spot.resource_id;
    data.deviceName = spot.resource_id;
    m_file->SaveHis(m_path, data);
  }
  return SUCCESS_X;
}

int CTCStorageByAbsolute::Check() {
  if (xbrother::util::IsNewDay(m_date)) {
    auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
    m_path = "/home/xbrother/tmpHistory/" + m_date;
    // m_path = "./tmpHistory/" + m_date;
    m_file->Rset();
  }
  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother