#pragma once
#include <memory>

#include "board.h"
#include "protocol/iec61850_command.h"
#include "protocol/iec61850model.h"

class IEC61850Board : public Board {
 public:
  XbrotherStatus iec61850status_{XbrotherStatus::UnKown};
  std::shared_ptr<IEC61850model> model;

  // report -> Iec61850 spot
  std::mutex reportMap_mu;
  std::mutex readDA_mu;
  std::unordered_map<std::string,
                     std::vector<std::shared_ptr<iec61850ReadSpot>>>
      reportMap;  //报告测点map
  std::unordered_map<std::string,
                     std::vector<std::shared_ptr<SpotValue>>>
      reportValueMap;  //报告测点值map

  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
      readSpotMap;                                         //非报告读测点
  std::vector<std::shared_ptr<SpotValue>> readSpotValues;  //非报告读测点值

  std::unordered_map<std::string, std::shared_ptr<iec61850WriteSpot>>
      refWriteSpotMap;
  // resourceid -> Iec61850 spot
  // std::mutex spotInfo_mu;
  // std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
  // spotinfoMap_;

  int testIedConnect();

  bool installReportMap(std::string report,
                        std::shared_ptr<iec61850ReadSpot> spotinfo);
  bool installReadSpotMap(std::shared_ptr<iec61850ReadSpot> spotinfo,
                          std::string fc_str);
  bool installWriteSpotMap(std::string ref,
                           std::shared_ptr<iec61850WriteSpot> spotinfo);

  int getDebugInfo(const std::string& debugId, std::string& result);
};