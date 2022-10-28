#pragma once
#include <memory>

#include "board.h"
#include "protocol/iec61850_command.h"
#include "protocol/iec61850model.h"

class IEC61850Board : public Board {
 public:
  XbrotherStatus iec61850status_{XbrotherStatus::UnKown};
  std::shared_ptr<iec61850model> model;

  // report -> Iec61850 spot
  std::mutex reportMap_mu;
  std::mutex readDA_mu;
  std::unordered_map<std::string,
                     std::vector<std::shared_ptr<iec61850ReadSpot>>>
      reportMap_;
  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
      resouceid_spot_map;  //非报告读测点
  std::unordered_map<std::string, std::shared_ptr<iec61850WriteSpot>>
      ref_writespot_map;
  // resourceid -> Iec61850 spot
  // std::mutex spotInfo_mu;
  // std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
  // spotinfoMap_;

  bool installReportMap(std::string report,
                        std::shared_ptr<iec61850ReadSpot> spotinfo);
  bool installreadDAvector(std::shared_ptr<iec61850ReadSpot> spotinfo,
                           std::string fc_str);
  bool installwritecontrol(std::string ref,
                           std::shared_ptr<iec61850WriteSpot> spotinfo);

  int GetDebugInfo(const std::string& debugId, std::string& result);
};