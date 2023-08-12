#include "hnep_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "../hnep_file/hnep_file_csv.h"
#include "hnep_storage_data_convert.h"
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
    HEEPHistoryData data;
    HNEPStorageDataConvert::RuleInfo2FileInfo(m_rule, m_lastValue.value, data);
    HNEPFileCsv::GetInstance().SaveHistory("", data);
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother