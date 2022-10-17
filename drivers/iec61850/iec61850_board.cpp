#include "iec61850_board.h"

bool IEC61850Board::installReportMap(std::string report, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  reportMap_mu.lock();
  reportMap_[report].push_back(spotinfo);
  reportMap_mu.unlock();
  return true;
}

bool IEC61850Board::installreadDAvector(std::shared_ptr<iec61850ReadSpot> spotinfo,std::string fc_str){
  readDA_mu.lock();
  spotinfo->fc_str = fc_str;
  this->resouceid_spot_map[spotinfo->resource_id] = spotinfo;
  std::cout<<"da's ref: "<<spotinfo->ref<<std::endl;
  readDA_mu.unlock();
  return true;
}

bool IEC61850Board::installwritecontrol(std::string ref,std::shared_ptr<iec61850WriteSpot> spotinfo){
  this->ref_writespot_map[ref] = spotinfo;
  return true;
}

// bool IEC61850Board::installSpotInfoMap(std::string resourceid, std::shared_ptr<iec61850ReadSpot> spotinfo) {
//   spotInfo_mu.lock();
//   spotinfoMap_[resourceid] = spotinfo;
//   spotInfo_mu.unlock();
//   return true;
// }
