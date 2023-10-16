#include "iec104_board.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <nlohmann/json.hpp>

#include "log/log.h"
IEC104Board::~IEC104Board() {
  Debug("board {} disconstruct", board_info_->resource_id);
}

int IEC104Board::testIedConnect() {
  return manager->tesetConnect();
}

void IEC104Board::addReadSpot(int addr, std::shared_ptr<Spot> spotinfo) {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  readSpots[addr] = spotinfo;
}

void IEC104Board::addWriteSpot(std::string resourceID, std::shared_ptr<Spot> spotinfo) {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  writeSpots[resourceID] = spotinfo;
}

int IEC104Board::getDebugInfo(const std::string& debugId, std::string& result) {
  std::lock_guard<std::mutex> lock(mtxDebug_);
  std::list<std::shared_ptr<IEC104CommandLog>> iec104Logs;
  std::list<std::shared_ptr<CommandLog>> logs;
  //此板卡是特殊模板调试设备
  if (board_info_->resource_id[0] == 'd') {
    //获取当前是佛停止采集
    bool debug_stop = true;
    for (uint i = 0; i < read_commands_.size(); ++i) {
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

    iec104Logs.swap(debugLogs);

    nlohmann::json jsCmdList = nlohmann::json::array();

    for (auto& log : iec104Logs) {
      nlohmann::json jsCmd;

      jsCmd["command_id"] = log->CmdId();
      jsCmd["error_code"] = 0x00;
      jsCmd["error_msg"] = "success";

      nlohmann::json jsInteract = nlohmann::json::array();

      auto& pkgList = log->packageList();
      for (auto& pkg : pkgList) {
        nlohmann::json jsPkg;
        jsPkg["packet"] = pkg;
        jsInteract.push_back(jsPkg);
      }

      jsCmd["interact"] = jsInteract;

      nlohmann::json jsSpotList = nlohmann::json::array();

      auto& spotList = log->spotList();

      for (auto& spot : spotList) {
        nlohmann::json jsSpot;
        int statu;
        jsSpot["name"] = spot[0];
        jsSpot["resource_id"] = spot[1];
        if (!absl::SimpleAtoi(spot[2], &statu))
          continue;
        jsSpot["status"] = statu;

        jsSpot["value"] = spot[3];
        jsSpot["id"] = spot[4];
        jsSpotList.push_back(jsSpot);
      }
      jsCmd["spots"] = jsSpotList;

      jsCmdList.push_back(jsCmd);
    }
    nlohmann::json jsData;
    jsData["commands"] = jsCmdList;
    jsData["debug_id"] = std::to_string(debugBeginTime_);
    jsData["resource_id"] = this->board_info_->resource_id;
    jsData["version"] = "2.0";

    nlohmann::json js;
    js["data"] = jsData;
    js["error_code"] = "00";
    js["error_msg"] = "success";
    result = js.dump();
  }
  return 0;
}

void IEC104Board::addConnect(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                             std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  manager->addConnection(board, host, tcpPort, addr, parameters, appLayerParameters);
}

void IEC104Board::setManager(std::shared_ptr<ConnectionManager> iec104manager) {
  manager = iec104manager;
}

std::unordered_map<int, std::shared_ptr<Spot>>& IEC104Board::getReadSpots() {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  return readSpots;
}

std::unordered_map<std::string, std::shared_ptr<Spot>>& IEC104Board::getWriteSpots() {
  std::lock_guard<std::mutex> guard(spotsMapMutex);
  return writeSpots;
}

int IEC104Board::controlValue(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  return manager->controlValue(spot_id, value);
}

bool IEC104Board::testConnect() {
  return manager->tesetConnect();
}

int IEC104Board::addDebugLog(std::shared_ptr<IEC104CommandLog> log) {
  uint64_t now = std::time(nullptr);
  std::lock_guard<std::mutex> lock(debugMutex);
  if ((now < debugBeginTime_) || (now - debugBeginTime_ > 60)) {  //主动停止调试日志
  } else {
    if (debugLogs.size() > 100) {
      debugLogs.pop_front();
    }
    debugLogs.push_back(log);
  }
  return 0;
}