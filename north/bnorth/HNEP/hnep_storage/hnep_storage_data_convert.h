#pragma once
#include <string>

#include "../hnep_file/hnep_file_csv.h"
#include "storage/b_storage_data_convert.h"

namespace xbrother {
namespace xboard {

class HNEPStorageDataConvert {
 public:
  HNEPStorageDataConvert() = default;
  ~HNEPStorageDataConvert() = default;
  static void RuleInfo2FileInfo(const BStorageRule &rule, const std::string &value, HEEPHistoryData &hisData);
};
}  // namespace xboard
}  // namespace xbrother