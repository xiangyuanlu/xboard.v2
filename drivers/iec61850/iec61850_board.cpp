#include "iec61850_board.h"

bool IEC61850Board::installReportMap(std::string report, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  reportMap_mu.lock();
  reportMap_[report].push_back(spotinfo);
  reportMap_mu.unlock();
  return true;
}

// bool IEC61850Board::installSpotInfoMap(std::string resourceid, std::shared_ptr<iec61850ReadSpot> spotinfo) {
//   spotInfo_mu.lock();
//   spotinfoMap_[resourceid] = spotinfo;
//   spotInfo_mu.unlock();
//   return true;
// }
