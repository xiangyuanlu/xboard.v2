#pragma once
#include <memory>

#include "board.h"
#include "protocol/iec61850model.h"
#include "protocol/iec61850_command.h"

class IEC61850Board : public Board {
  public:
  XbrotherStatus iec61850status_{XbrotherStatus::UnKown};
  std::shared_ptr<iec61850model> model;

  // report -> Iec61850 spot
  std::mutex reportMap_mu;
  std::unordered_map<std::string, std::vector<std::shared_ptr<iec61850ReadSpot>>> reportMap_;
  // resourceid -> Iec61850 spot
  // std::mutex spotInfo_mu;
  // std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>> spotinfoMap_;

  bool installReportMap(std::string report, std::shared_ptr<iec61850ReadSpot> resourceid);
  // bool installSpotInfoMap(std::string resourceid, std::shared_ptr<iec61850ReadSpot> spotinfo);
};