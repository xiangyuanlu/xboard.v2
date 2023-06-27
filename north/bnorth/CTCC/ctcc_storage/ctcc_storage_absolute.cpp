#include "ctcc_storage_absolute.h"

#include "../ctcc_file/ctcc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCCStorageByAbsolute::CTCCStorageByAbsolute() {}
CTCCStorageByAbsolute::~CTCCStorageByAbsolute() {}

int CTCCStorageByAbsolute::Init(const std::string& type) { return SUCCESS_X; }

int CTCCStorageByAbsolute::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if (abs(curVal - lastVal) >= m_rule.absoluteVal) {
    TelcomHisData data;
    data.SUID = m_rule.SUID;
    data.SPID = m_rule.SPID;
    data.spNiceName = m_rule.SPName;
    data.deviceId = m_rule.deviceId;
    data.deviceName = m_rule.deviceName;
    data.resourceId = m_lastValue.resource_id;
    data.triggerVal = spot.value;
    data.meanings = "0";
    data.recordTime = xbrother::util::GetLocalTime();
    // m_file->SaveHis(m_path, data);
    CTCCFileXml::GetInstance().SaveHis("", data);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother