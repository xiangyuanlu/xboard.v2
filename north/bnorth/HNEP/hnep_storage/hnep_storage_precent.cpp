#include "hnep_storage_precent.h"

#include "../hnep_file/hnep_file_csv.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
HNEPStorageByPrecent::HNEPStorageByPrecent() {}
HNEPStorageByPrecent::~HNEPStorageByPrecent() {}

int HNEPStorageByPrecent::Init(const std::string& type) { return SUCCESS_X; }

int HNEPStorageByPrecent::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) / curVal) > (m_rule.percentVal / 100.0)) {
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
  m_lastValue = spot;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother