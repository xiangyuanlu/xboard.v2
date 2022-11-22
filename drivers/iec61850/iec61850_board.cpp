#include "iec61850_board.h"

#include <absl/strings/str_split.h>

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

int IEC61850Board::testIedConnect() {
  std::string IPA, IPB, port;
  /*读board的信息*/
  std::map<std::string_view, std::string_view> transferParams =
      absl::StrSplit(board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> protocolParams =
      absl::StrSplit(board_info_->protocol_param, absl::ByAnyChar(";="));

  IPA = std::string(transferParams["ip1"]);
  IPB = std::string(transferParams["ip2"]);
  port = std::string(transferParams["port"]);

  IedClientError err1;
  IedClientError err2;
  IedConnection connA;
  IedConnection connB;
  connA = IedConnection_create();
  connB = IedConnection_create();

  IedConnection_connect(connA, &err1, IPA.c_str(), std::stoi(port));
  IedConnection_connect(connB, &err2, IPB.c_str(), std::stoi(port));

  IedConnection_close(connA);
  IedConnection_close(connB);
  IedConnection_destroy(connA);
  IedConnection_destroy(connB);
  if (err1 == IedClientError::IED_ERROR_OK ||
      err2 == IedClientError::IED_ERROR_OK) {
    return 0;
  } else {
    return err1;
  }
}
// bool IEC61850Board::installSpotInfoMap(std::string resourceid,
// std::shared_ptr<iec61850ReadSpot> spotinfo) {
//   spotInfo_mu.lock();
//   spotinfoMap_[resourceid] = spotinfo;
//   spotInfo_mu.unlock();
//   return true;
// }
