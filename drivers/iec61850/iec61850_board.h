#pragma once
#include <memory>

#include "board.h"
#include "iec61850/iec61850model.h"
#include "protocol/iec61850_command.h"

class IEC61850Board : public Board {
  public:
  std::shared_ptr<iec61850model> model;
  // 以下两个map都是读测点的部分
  // 是否要加锁，看后续情况
  // report -> Iec61850 spot
  std::mutex reportMap_mu;
  std::unordered_map<std::string, std::vector<std::shared_ptr<iec61850ReadSpot>>> reportMap_;
  // resourceid -> Iec61850 spot
  std::mutex spotInfo_mu;
  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>> spotinfoMap_;

  bool installReportMap(std::string report, std::shared_ptr<iec61850ReadSpot> resourceid);
  bool installSpotInfoMap(std::string resourceid, std::shared_ptr<iec61850ReadSpot> spotinfo);
};