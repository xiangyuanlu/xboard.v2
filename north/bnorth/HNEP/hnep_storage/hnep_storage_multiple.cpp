#include "hnep_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "../hnep_file/hnep_file_csv.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
HNEPStorageByMultiple::HNEPStorageByMultiple() {}
HNEPStorageByMultiple::~HNEPStorageByMultiple() {}

int HNEPStorageByMultiple::Init(const std::string& type) { return SUCCESS_X; }

int HNEPStorageByMultiple::Storage(const SpotValue& spot) {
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
    // CTCCFileXml::GetInstance().SaveHis("", data);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother