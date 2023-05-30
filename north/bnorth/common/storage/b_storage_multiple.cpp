#include "b_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BStorageByMultiple::BStorageByMultiple() {}
BStorageByMultiple::~BStorageByMultiple() {}

int BStorageByMultiple::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) > m_rule.intervalVal) || (abs(curVal - lastVal) / curVal) > m_rule.percentVal) {
    BaseData data;
    data.SUID = m_rule.SUID;
    data.SPID = m_rule.SPID;
    data.spNiceName = m_rule.SPName;
    data.deviceId = m_rule.deviceId;
    data.deviceName = m_rule.deviceName;
    data.resourceId = m_lastValue.resource_id;
    m_file->SaveHis("", data);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother