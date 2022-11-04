#include "iec61850_board.h"

#include <nlohmann/json.hpp>

bool IEC61850Board::installReportMap(
    std::string report, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  reportMap_mu.lock();
  reportMap[report].push_back(spotinfo);
  reportMap_mu.unlock();
  return true;
}

bool IEC61850Board::installReadSpotMap(
    std::shared_ptr<iec61850ReadSpot> spotinfo, std::string fc_str) {
  readDA_mu.lock();
  spotinfo->fc_str = fc_str;
  this->resouceidSpotMap[spotinfo->resource_id] = spotinfo;
  std::cout << "da's ref: " << spotinfo->ref << std::endl;
  readDA_mu.unlock();
  return true;
}

bool IEC61850Board::installWriteSpotMap(
    std::string ref, std::shared_ptr<iec61850WriteSpot> spotinfo) {
  this->refWriteSpotMap[ref] = spotinfo;
  return true;
}

int IEC61850Board::GetDebugInfo(const std::string& debugId,
                                std::string& result) {
  nlohmann::json js;
  js["data"] = "jsData";
  js["error_code"] = "00";
  js["error_msg"] = "success";

  result = js.dump();
  return 0;
}
// bool IEC61850Board::installSpotInfoMap(std::string resourceid,
// std::shared_ptr<iec61850ReadSpot> spotinfo) {
//   spotInfo_mu.lock();
//   spotinfoMap_[resourceid] = spotinfo;
//   spotInfo_mu.unlock();
//   return true;
// }
