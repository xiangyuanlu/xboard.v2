#include "hnep_storage_precent.h"

#include "../hnep_file/hnep_file_csv.h"
#include "hnep_storage_data_convert.h"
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
    HEEPHistoryData data;
    HNEPStorageDataConvert::RuleInfo2FileInfo(m_rule, m_lastValue.value, data);
    HNEPFileCsv::GetInstance().SaveHistory("", data);
  }
  m_lastValue = spot;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother