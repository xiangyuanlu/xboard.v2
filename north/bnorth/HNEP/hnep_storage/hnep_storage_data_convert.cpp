#include "hnep_storage_data_convert.h"

#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {

// calss CTCCStorageDataConvert
void HNEPStorageDataConvert::RuleInfo2FileInfo(const BStorageRule &rule, const std::string &value,
                                               HEEPHistoryData &hisData) {
  hisData.SUID = rule.SUID;
  hisData.SPID = rule.SPID;
  hisData.spNiceName = rule.SPName;
  hisData.deviceId = rule.deviceId;
  hisData.deviceName = rule.deviceName;
  hisData.SignalDesc = "";
  hisData.SignalType = rule.SPType;
  hisData.SingalID = rule.SPID;
  hisData.SingalNumber = rule.SPNum;
  hisData.Time = xbrother::util::GetLocalTime();
  hisData.Value = value;
  hisData.resourceId = rule.reId;
}

}  // namespace xboard
}  // namespace xbrother