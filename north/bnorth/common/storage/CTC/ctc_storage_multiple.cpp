#include "ctc_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "file/CTC/ctc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCStorageByMultiple::CTCStorageByMultiple() {}
CTCStorageByMultiple::~CTCStorageByMultiple() {}

int CTCStorageByMultiple::Init(const std::string& type) {
  if (type == "scv" || type == "txt")
    m_file = std::make_shared<BFileCsv>();
  else if (type == "xml")
    m_file = std::make_shared<CTCFileXml>();

  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_path = "/home/xbrother/tmpData/Spot/" + m_date;

  m_file->Init(m_path, m_rule.SUID);
  return SUCCESS_X;
}

int CTCStorageByMultiple::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) > m_rule.intervalVal) || (abs(curVal - lastVal) / curVal) > m_rule.percentVal) {
    TelcomHisData data;
    data.SUID = m_rule.SUID;
    data.SPID = m_rule.SPID;
    data.spNiceName = m_rule.SPName;
    data.deviceId = m_rule.deviceId;
    data.deviceName = m_rule.deviceName;
    data.resourceId = m_lastValue.resource_id;
    data.meanings = m_rule.percentVal;
    data.triggerVal = spot.value;
    m_file->SaveHis(m_path, data);
  }
  return SUCCESS_X;
}

// int CTCStorageByMultiple::Check() {
//   if (xbrother::util::IsNewDay(m_date)) {
//     auto strTmpDate = xbrother::util::GetDateFileName();
//     m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
//     m_path = "/home/xbrother/tmpHistory/" + m_date;
//     m_file->Reset();
//   }
//   return SUCCESS_X;
// }
}  // namespace xboard
}  // namespace xbrother