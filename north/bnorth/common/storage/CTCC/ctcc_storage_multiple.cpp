#include "ctcc_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "file/CTCC/ctcc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCCStorageByMultiple::CTCCStorageByMultiple() {}
CTCCStorageByMultiple::~CTCCStorageByMultiple() {}

int CTCCStorageByMultiple::Init(const std::string& type) { return SUCCESS_X; }

int CTCCStorageByMultiple::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) > m_rule.intervalVal) || (abs(curVal - lastVal) / curVal) > (m_rule.percentVal / 100.0)) {
    TelcomHisData data;
    data.SUID = m_rule.SUID;
    data.SPID = m_rule.SPID;
    data.spNiceName = m_rule.SPName;
    data.deviceId = m_rule.deviceId;
    data.deviceName = m_rule.deviceName;
    data.resourceId = m_lastValue.resource_id;
    data.meanings = "0";
    data.triggerVal = spot.value;
    data.recordTime = xbrother::util::GetLocalTime();
    // m_file->SaveHis(m_path, data);
    CTCCFileXml::GetInstance().SaveHis("", data);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother