#include "iec61850_board.h"

#include <absl/strings/str_split.h>

#include <nlohmann/json.hpp>

bool IEC61850Board::installReportMap(
    std::string report, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  reportMap_mu.lock();
  reportMap[report].push_back(spotinfo);
  reportMap_mu.unlock();
  std::shared_ptr<SpotValue> spotValue(
      new SpotValue(spotinfo->id, spotinfo->resource_id, "-",
                    XbrotherStatus::CommunicationError, 0, 0, 0));
  reportValueMap[report].push_back(spotValue);
  return true;
}

bool IEC61850Board::installReadSpotMap(
    std::shared_ptr<iec61850ReadSpot> spotinfo, std::string fc_str) {
  readDA_mu.lock();
  spotinfo->fc_str = fc_str;
  this->readSpotMap[spotinfo->resource_id] = spotinfo;
  readDA_mu.unlock();
  std::shared_ptr<SpotValue> spotValue(
      new SpotValue(spotinfo->id, spotinfo->resource_id, "-",
                    XbrotherStatus::CommunicationError, 0, 0, 0));
  readSpotValues.push_back(spotValue);
  return true;
}

bool IEC61850Board::installWriteSpotMap(
    std::string ref, std::shared_ptr<iec61850WriteSpot> spotinfo) {
  this->refWriteSpotMap[ref] = spotinfo;
  return true;
}

int IEC61850Board::getDebugInfo(const std::string& debugId,
                                std::string& result) {
  Info("result1 :{}", result);
  std::lock_guard<std::mutex> lock(mtxDebug_);
  std::list<std::shared_ptr<CommandLog>> logs;
  if (board_info_->resource_id[0] == 'd') {  //此板卡是特殊模板调试设备
    Info("d");
    //获取当前是佛停止采集
    bool debug_stop = true;
    for (int i = 0; i < read_commands_.size(); ++i) {
      auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
      if (cmd != nullptr && true == cmd->inDebug) {
        debug_stop = false;
        break;
      }
    }

    logs.swap(debugLogs_);

    nlohmann::json jsDebugInfo = nlohmann::json::array();

    for (auto& log : logs) {
      nlohmann::json jsDebug;
      jsDebug["is_tip"] = false;
      jsDebug["has_error"] = log->ErrCode() != 0 ? true : false;
      jsDebug["error_msg"] = log->ErrMsg();

      nlohmann::json jsContent = nlohmann::json::array();
      auto& pkgList = log->PackageList();

      for (auto& pkg : pkgList) {
        jsContent.push_back(pkg);
      }

      auto& spotList = log->SpotList();
      for (auto& spot : spotList) {
        // ID + name + value
        std::string spot_info = spot[4] + "  " + spot[0] + "  " + spot[3];
        jsContent.push_back(spot_info);
      }
      jsDebug["content"] = jsContent;
      jsDebugInfo.push_back(jsDebug);
    }

    nlohmann::json jsData;
    jsData["debug_id"] = board_info_->resource_id;
    jsData["debug_info"] = jsDebugInfo;
    jsData["end"] = debug_stop;
    nlohmann::json js;
    js["data"] = jsData;
    js["error_code"] = "00";
    js["error_msg"] = "success";

    result = js.dump();
  } else {
    debugBeginTime_ = std::time(nullptr);
    bool inDebug = false;
    //判断是否有指令处于调试状态
    for (int i = 0; i < read_commands_.size(); ++i) {
      auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
      if (cmd != nullptr) {
        if (cmd->inDebug) {
          inDebug = true;
          break;
        }
      }
    }

    // 若设备不处于调试状态，把设备的所有读指令设为调试状态
    if (inDebug == false) {
      for (int i = 0; i < read_commands_.size(); ++i) {
        auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
        if (cmd != nullptr) {
          cmd->inDebug = true;
          cmd->skiped = false;
        }
      }
    }
    Info("swap");
    logs.swap(debugLogs_);

    nlohmann::json jsCmdList = nlohmann::json::array();

    int i = 0;
    for (auto& log : logs) {
      Info("log>>>");
      nlohmann::json jsCmd;

      jsCmd["command_id"] = log->CmdId();
      jsCmd["error_code"] = log->ErrCode();
      jsCmd["error_msg"] = log->ErrMsg();

      nlohmann::json jsInteract = nlohmann::json::array();

      auto& pkgList = log->PackageList();
      for (auto& pkg : pkgList) {
        nlohmann::json jsPkg;
        jsPkg["packet"] = pkg;
        jsInteract.push_back(jsPkg);
      }

      jsCmd["interact"] = jsInteract;

      nlohmann::json jsSpotList = nlohmann::json::array();

      auto& spotList = log->SpotList();

      for (auto& spot : spotList) {
        nlohmann::json jsSpot;
        int statu;
        jsSpot["name"] = spot[0];
        jsSpot["resource_id"] = spot[1];
        // absl::SimpleAtoi(spot[2], &statu);
        // jsSpot["status"] = statu;

        jsSpot["value"] = spot[3];
        jsSpot["id"] = spot[4];
        jsSpotList.push_back(jsSpot);
      }

      if (i == 0) {
        for (auto& par : reportMap) {
          auto& reportSpotList = reportValueMap.at(par.first);
          for (uint i = 0; i < par.second.size(); i++) {
            nlohmann::json jsSpot;
            jsSpot["name"] = par.second[i]->name;
            jsSpot["resource_id"] = reportSpotList[i]->resource_id;
            jsSpot["status"] = "1";
            jsSpot["value"] = reportSpotList[i]->value;
            jsSpot["id"] = reportSpotList[i]->id;
            jsSpotList.push_back(jsSpot);
          }
        }
        for (uint i = 0; i < readSpotValues.size(); i++) {
          auto& spot = readSpotMap.at(readSpotValues[i]->resource_id);
          nlohmann::json jsSpot;
          jsSpot["name"] = spot->name;
          jsSpot["resource_id"] = readSpotValues[i]->resource_id;
          jsSpot["status"] = "1";
          jsSpot["value"] = readSpotValues[i]->value;
          jsSpot["id"] = readSpotValues[i]->id;
          jsSpotList.push_back(jsSpot);
        }
      }
      jsCmd["spots"] = jsSpotList;

      jsCmdList.push_back(jsCmd);
      i++;
    }
    nlohmann::json jsCmd;
    nlohmann::json jsSpotList = nlohmann::json::array();

    for (auto& log : logs) {
      jsCmd["command_id"] = log->CmdId();
      jsCmd["error_code"] = log->ErrCode();
      jsCmd["error_msg"] = log->ErrMsg();

      nlohmann::json jsInteract = nlohmann::json::array();

      auto& pkgList = log->PackageList();
      for (auto& pkg : pkgList) {
        nlohmann::json jsPkg;
        jsPkg["packet"] = pkg;
        jsInteract.push_back(jsPkg);
      }

      jsCmd["interact"] = jsInteract;
    }

    for (auto& par : reportMap) {
      auto& reportSpotList = reportValueMap.at(par.first);
      for (uint i = 0; i < par.second.size(); i++) {
        nlohmann::json jsSpot;
        jsSpot["name"] = par.second[i]->name;
        jsSpot["resource_id"] = reportSpotList[i]->resource_id;
        jsSpot["status"] = "1";
        jsSpot["value"] = reportSpotList[i]->value;
        jsSpot["id"] = reportSpotList[i]->id;
        jsSpotList.push_back(jsSpot);
      }
    }
    for (uint i = 0; i < readSpotValues.size(); i++) {
      auto& spot = readSpotMap.at(readSpotValues[i]->resource_id);
      nlohmann::json jsSpot;
      jsSpot["name"] = spot->name;
      jsSpot["resource_id"] = readSpotValues[i]->resource_id;
      jsSpot["status"] = "1";
      jsSpot["value"] = readSpotValues[i]->value;
      jsSpot["id"] = readSpotValues[i]->id;
      jsSpotList.push_back(jsSpot);
    }
    jsCmd["spots"] = jsSpotList;
    jsCmdList.push_back(jsCmd);

    nlohmann::json jsData;
    Info("commands : {}", jsCmdList);
    jsData["commands"] = jsCmdList;
    jsData["debug_id"] = std::to_string(debugBeginTime_);
    jsData["resource_id"] = this->board_info_->resource_id;
    jsData["version"] = "2.0";

    nlohmann::json js;
    js["data"] = jsData;
    js["error_code"] = "00";
    js["error_msg"] = "success111";
    result = js.dump();
  }

  // if (iec61850status_ == XbrotherStatus::Normal) {
  //   std::list<std::shared_ptr<CommandLog>> logs;
  //   logs.swap(debugLogs_);
  //   nlohmann::json jsDebugInfo = nlohmann::json::array();

  //   nlohmann::json jsCmdList = nlohmann::json::array();
  //   nlohmann::json jsCmd;
  //   nlohmann::json jsSpotList = nlohmann::json::array();

  //   for (auto& log : logs) {
  //     jsCmd["command_id"] = log->CmdId();
  //     jsCmd["error_code"] = log->ErrCode();
  //     jsCmd["error_msg"] = log->ErrMsg();

  //     nlohmann::json jsInteract = nlohmann::json::array();

  //     auto& pkgList = log->PackageList();
  //     for (auto& pkg : pkgList) {
  //       nlohmann::json jsPkg;
  //       jsPkg["packet"] = pkg;
  //       jsInteract.push_back(jsPkg);
  //     }

  //     jsCmd["interact"] = jsInteract;
  //   }

  //   for (auto& par : reportMap) {
  //     auto& reportSpotList = reportValueMap.at(par.first);
  //     for (uint i = 0; i < par.second.size(); i++) {
  //       nlohmann::json jsSpot;
  //       jsSpot["name"] = par.second[i]->name;
  //       jsSpot["resource_id"] = reportSpotList[i]->resource_id;
  //       jsSpot["status"] = "1";
  //       jsSpot["value"] = reportSpotList[i]->value;
  //       jsSpot["id"] = reportSpotList[i]->id;
  //       jsSpotList.push_back(jsSpot);
  //     }
  //   }
  //   for (uint i = 0; i < readSpotValues.size(); i++) {
  //     auto& spot = readSpotMap.at(readSpotValues[i]->resource_id);
  //     nlohmann::json jsSpot;
  //     jsSpot["name"] = spot->name;
  //     jsSpot["resource_id"] = readSpotValues[i]->resource_id;
  //     jsSpot["status"] = "1";
  //     jsSpot["value"] = readSpotValues[i]->value;
  //     jsSpot["id"] = readSpotValues[i]->id;
  //     jsSpotList.push_back(jsSpot);
  //   }
  //   jsCmd["spots"] = jsSpotList;
  //   jsCmdList.push_back(jsCmd);

  //   nlohmann::json jsData;
  //   jsData["commands"] = jsCmdList;
  //   jsData["debug_id"] = std::to_string(debugBeginTime_);
  //   jsData["resource_id"] = this->board_info_->resource_id;
  //   jsData["version"] = "2.0";

  //   nlohmann::json js;
  //   js["data"] = jsData;
  //   js["error_code"] = "00";
  //   js["error_msg"] = "success";
  //   result = js.dump();
  // }
  Info("result1 :{}", result);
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
