#pragma once
#include <memory>

#include "board.h"
#include "protocol/iec61850_command.h"
#include "protocol/iec61850model.h"

class IEC61850Board : public Board {
 public:
  ~IEC61850Board(){};
  //   XbrotherStatus iec61850status_{XbrotherStatus::UnKown};
  std::shared_ptr<IEC61850Model> model;

  // report -> Iec61850 spot
  std::mutex reportMap_mu;
  std::mutex readDA_mu;
  std::unordered_map<std::string,
                     std::vector<std::shared_ptr<iec61850ReadSpot>>>
      reportMap;  //报告测点map

  std::vector<std::shared_ptr<SpotValue>> reportValues;  //报告测点值

  std::unordered_map<std::string, std::shared_ptr<iec61850ReadSpot>>
      readSpotMap;                                         //非报告读测点
  std::vector<std::shared_ptr<SpotValue>> readSpotValues;  //非报告读测点值

  std::unordered_map<std::string, std::shared_ptr<iec61850WriteSpot>>
      refWriteSpotMap;
  std::unordered_map<uint32_t, uint32_t> refReadLocSpotMap;
  int testIedConnect();

  bool installReportMap(std::string report,
                        std::shared_ptr<iec61850ReadSpot> spotinfo, uint reportIndex);
  bool installReadSpotMap(std::shared_ptr<iec61850ReadSpot> spotinfo);
  bool installWriteSpotMap(std::string ref,
                           std::shared_ptr<iec61850WriteSpot> spotinfo);

  int getDebugInfo(const std::string& debugId, std::string& result);
};