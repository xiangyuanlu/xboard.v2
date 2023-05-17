#include "ctc_storage_precent.h"

#include "file/CTC/ctc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCStorageByPrecent::CTCStorageByPrecent() {}
CTCStorageByPrecent::~CTCStorageByPrecent() {}

int CTCStorageByPrecent::Init(const std::string& type) {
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

int CTCStorageByPrecent::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) / curVal) > m_rule.percentVal) {
    TelcomHisData data;
    data.spid = spot.resource_id;
    data.deviceID = spot.resource_id;
    data.deviceName = spot.resource_id;
    data.triggerVal = spot.value;
    data.recordTime = "";
    data.meanings = "";
    m_file->SaveHis("", data);
  }
  m_lastValue = spot;
  return SUCCESS_X;
}

// int CTCStorageByPrecent::Check() {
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