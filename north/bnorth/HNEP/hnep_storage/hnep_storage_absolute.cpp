#include "hnep_storage_absolute.h"

#include "../hnep_file/hnep_file_csv.h"
#include "hnep_storage_data_convert.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
HNEPStorageByAbsolute::HNEPStorageByAbsolute() {}
HNEPStorageByAbsolute::~HNEPStorageByAbsolute() {}

int HNEPStorageByAbsolute::Init(const std::string& type) { return SUCCESS_X; }

int HNEPStorageByAbsolute::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if (abs(curVal - lastVal) >= m_rule.absoluteVal) {
    HEEPHistoryData data;
    HNEPStorageDataConvert::RuleInfo2FileInfo(m_rule, spot.value, data);
    HNEPFileCsv::GetInstance().SaveHistory("", data);
  }
  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother