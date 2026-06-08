#include "board.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>

#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <string_view>
#include <vector>

#include "calc/calc_engine.h"
#include "log/log.h"
#include "internal/pkg/env/env.h"

/*
///funcTxt :转换函数的表达式
*/
std::pair<int, std::string> Board::AddTransFunc(const std::string& funcTxtRaw, int id) {
  if (funcTxtRaw.empty()) return {-1, ""};

  // auto funcTxtIn = absl::StrReplaceAll(funcTxtRaw, {{"y" + std::to_string(id), "x"}});
  //正则匹配正确才replace ， 直接替换会出错  例如 id为2 的测点  转换函数为  x+y264*y265 -> x+x64*x65
  std::string funcTxtIn;
  std::regex pattern("y" + std::to_string(id) + "\\b");
  funcTxtIn = std::regex_replace(funcTxtRaw, pattern, "x");

  std::string_view funcView = absl::StripLeadingAsciiWhitespace(funcTxtIn);
  std::string funcTxt = absl::StrReplaceAll(funcView, {{"（", "("}, {"）", ")"}, {"　", " "}, {"｛", "{"}, {"｝", "}"}, {"：", ":"}});  //全角替换成半角
  if (absl::StartsWithIgnoreCase(funcTxt, "lua:")) {
    if (calcLua == nullptr) {
      calcLua = drivers::foundation::cal::CreateEngine("lua");
    }

    std::vector<std::string_view> luaExpr = absl::StrSplit(absl::StripAsciiWhitespace(funcTxt), "lua:", absl::SkipEmpty());

    if (luaExpr.size() == 1) {
      std::string luaTxt = std::string(luaExpr[0]);
      calcLua->AddExpression(luaTxt);

      return {1, luaTxt};
    }
  } else {
    if (calcExpr == nullptr) {
      calcExpr = drivers::foundation::cal::CreateEngine("");
    }
    calcExpr->AddExpression(funcTxt);
    return {0, funcTxt};
  }

  return {-1, ""};
}

void Board::CompileFunc() {
  if (calcExpr != nullptr) {
    calcExpr->Compile();
  }
  if (calcLua != nullptr) {
    calcLua->Compile();
  }
}

std::string Board::StartTrace(const std::string& param) {
  std::string ip = "";
  std::string filePath = "";
  int port = 0;
  int duration = 0;
  std::vector<int> commands;
  std::string cmdParam;
  int fileSize = 0;
  int onlyAbnormal = 0;
  int recycleCapture = 0;
  int mode = 0;

  try {
    std::map<std::string, std::string> paramResult = absl::StrSplit(param, absl::ByAnyChar(";="));
    if (paramResult.find("ip") != paramResult.end()) {
      ip = paramResult["ip"];
      absl::SimpleAtoi(paramResult["port"], &port);
    }
    if (paramResult.find("file_path") != paramResult.end()) {
      filePath = paramResult["file_path"];
    }

    if (paramResult.find("duration") != paramResult.end()) {
      absl::SimpleAtoi(paramResult["duration"], &duration);
    }
    if (paramResult.find("file_size") != paramResult.end()) {
      absl::SimpleAtoi(paramResult["file_size"], &fileSize);
    }
    if (paramResult.find("only_abnormal") != paramResult.end()) {
      absl::SimpleAtoi(paramResult["only_abnormal"], &onlyAbnormal);
    }
    if (paramResult.find("recycle_capture") != paramResult.end()) {
      absl::SimpleAtoi(paramResult["recycle_capture"], &recycleCapture);
    }
    if (paramResult.find("mode") != paramResult.end()) {
      absl::SimpleAtoi(paramResult["mode"], &mode);
    }
    if (duration > 7 * 24) {
      duration = 7 * 24;
    }
    cmdParam = paramResult["commands"];
    std::vector<std::string> cmdList = absl::StrSplit(cmdParam, absl::ByChar(','), absl::SkipEmpty());
    for (const auto& cmd : cmdList) {
      int cmdInt = 0;
      absl::SimpleAtoi(cmd, &cmdInt);
      commands.push_back(cmdInt);
    }
  } catch (...) {
    nlohmann::json jsErr;
    jsErr["error_code"] = "99";
    jsErr["error_msg"] = "param invalid";
    return jsErr.dump();
  }

  capture_.Start(board_info_->resource_id, ip, port, duration, cmdParam, fileSize, filePath, onlyAbnormal,
                 recycleCapture, mode);

  Info("start capture, param {}", param);
  for (int i = 0; i < commands.size(); ++i) {
    int idx = commands[i];
    if (idx >= read_commands_.size()) continue;
    auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[idx]);
    if (cmd != nullptr) {
      cmd->inTrace = true;
    }
  }
  nlohmann::json jsOK;
  jsOK["error_code"] = "00";
  jsOK["error_msg"] = "success";

  return jsOK.dump();
}
std::string Board::StopTrace(const std::string& param) {
  capture_.Stop();

  for (int i = 0; i < read_commands_.size(); ++i) {
    auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
    if (cmd != nullptr) {
      cmd->inTrace = false;
    }
  }
  nlohmann::json jsOK;
  jsOK["error_code"] = "00";
  jsOK["error_msg"] = "success";

  return jsOK.dump();
}

std::string Board::TraceStatus() { return capture_.Status(); }

std::variant<int64_t, double, std::string> Board::GetSpotValue(int idx) {
  if (idx < 0) {
    return std::variant<int64_t, double, std::string>((int64_t)0);
  }

  if (auto kv = spotByIdx_.find(idx); kv != spotByIdx_.end()) {
    std::lock_guard<std::mutex> lock(kv->second->mtxVal_);
    return kv->second->lastValue_;
  }

  return std::variant<int64_t, double, std::string>((int64_t)0);
}

int Board::TestConnect() {
  int sz = read_commands_.size();
  if (sz < 1) return 0;  //无测点读测点 就认为OK

  auto cmdTst = read_commands_[sz - 1];
  std::shared_ptr<Command> cmd;
  {
    std::lock_guard<std::mutex> lock(mtxWrCmd_);
    cmd = std::dynamic_pointer_cast<Command>(cmdTst);
    cmd->forceExec_ = true;  //在停止采集的状态下，强制执行此指令
    write_commands_.push_back(cmdTst);
  }
  if (cmd != nullptr) {
    return cmd->Wait();
  }
  return 0;
}
int Board::Control(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value) {
  std::string valTxt;
  switch (value.index()) {
    case 0:
      valTxt = std::to_string(std::get<0>(value));
      break;
    case 1:
      valTxt = std::to_string(std::get<1>(value));
      break;
    case 2:
      valTxt = std::get<2>(value);
  }
  Info("spot_id:{} Control msg:{}", spot_id, valTxt);
  if (auto kv = cmdById_.find(spot_id); kv != cmdById_.end()) {
    auto valNew = value;
    auto cmdNew = kv->second->Clone(valNew);
    if (cmdNew == nullptr) {
      Error("Clone Error , can't get cmd");
      return -2;
    }
    {
      std::lock_guard<std::mutex> lock(mtxWrCmd_);

      write_commands_.push_back(cmdNew);
    }

    std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(cmdNew);

    if (cmd != nullptr) {
      return (cmd->Wait() & 0xff);
    }

    return 0;
  }
  //兼容标准化ID构成的测点ID
  std::vector<std::string> vec = absl::StrSplit(spot_id, "_");
  if (vec.size() >= 5) {
    std::string standID = vec[2] + "_" + vec[3] + "_" + vec[4];
    for (auto& c : cmdById_) {
      std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(c.second);
      if (!cmd->spots_.empty() && cmd->spots_[0]->standard_id == standID) {
        auto valNew = value;
        auto cmdNew = c.second->Clone(valNew);
        if (cmdNew == nullptr) {
          Error("Clone Error , can't get cmd");
          return -2;
        }
        {
          std::lock_guard<std::mutex> lock(mtxWrCmd_);

          write_commands_.push_back(cmdNew);
        }

        std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(cmdNew);

        if (cmd != nullptr) {
          return (cmd->Wait() & 0xff);
        }
        return 0;
      }
    }
  }
  Error("Can't find command by spot_id:{}", spot_id);
  return -1;
}

int Board::SetDebug(const std::string& cmdsDebug) {
  std::lock_guard<std::mutex> lock(mtxDebug_);
  debugBeginTime_ = std::time(nullptr);
  std::vector<std::string> cmdList = absl::StrSplit(cmdsDebug, absl::ByAnyChar(",，"), absl::SkipEmpty());

  std::set<int> cmdDebugSet;
  for (auto& cmdTxt : cmdList) {
    int cmdIdx;
    if (absl::SimpleAtoi(cmdTxt, &cmdIdx)) {
      cmdDebugSet.insert(cmdIdx);
    }
  }

  bool inDebug = false;

  for (int i = 0; i < read_commands_.size(); ++i) {
    auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
    if (cmd != nullptr) {
      cmd->inDebug = false;
      cmd->skiped = false;

      if (auto cmdIdx = cmdDebugSet.find(i); cmdIdx != cmdDebugSet.end()) {
        cmd->inDebug = true;
        cmd->debugCnt_ = 0;
        inDebug = true;
      }
    }
  }

  if (inDebug) {  //板卡处于调试状态，将不是处于调试状态下的命令全部跳过不执行
    status_.StartCollect();
    for (int i = 0; i < read_commands_.size(); ++i) {
      auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
      if (cmd != nullptr) {
        if (cmd->inDebug == false) {
          cmd->skiped = true;
        }
      }
    }
  }

  return 0;
}

int Board::GetDebugLog(const std::string& debugId, std::string& result) {
  std::lock_guard<std::mutex> lock(mtxDebug_);
  std::list<std::shared_ptr<CommandLog>> logs;
  if (board_info_->resource_id[0] == 'd') {  //此板卡是特殊模板调试设备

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

    if (!debugId.empty()) {
      // link spot_data/debug requests expect all read commands. A previous
      // command-specific debug may leave only one command inDebug, so refresh
      // all read commands when the caller provides a debug_id.
      for (int i = 0; i < read_commands_.size(); ++i) {
        auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
        if (cmd != nullptr) {
          cmd->inDebug = true;
          cmd->skiped = false;
        }
      }
    } else {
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
    }

    logs.swap(debugLogs_);

    nlohmann::json jsCmdList = nlohmann::json::array();

    for (auto& log : logs) {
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
        absl::SimpleAtoi(spot[2], &statu);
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
    jsData["debug_id"] = debugId.empty() ? std::to_string(debugBeginTime_) : debugId;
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
int Board::AddDebugLog(std::shared_ptr<CommandLog> log) {
  uint64_t now = std::time(nullptr);
  std::lock_guard<std::mutex> lock(mtxDebug_);
  if ((now < debugBeginTime_) || (now - debugBeginTime_ > 30)) {  //主动停止调试日志
    for (int i = 0; i < read_commands_.size(); ++i) {
      auto cmd = std::dynamic_pointer_cast<Command>(read_commands_[i]);
      if (cmd != nullptr) {
        cmd->inDebug = false;
        cmd->skiped = false;
        if (board_info_->resource_id[0] == 'd') this->status_.StopCollet();
      }
    }
  } else {
    if (debugLogs_.size() > 100) {
      debugLogs_.pop_front();
    }
    debugLogs_.push_back(log);
  }
  return 0;
}

int Board::GetCommands(std::string& param) {
  nlohmann::json jsCmdList = nlohmann::json::array();

  int cmdIdx = 0;
  for (auto iCmd : read_commands_) {
    auto cmd = std::dynamic_pointer_cast<Command>(iCmd);
    if (cmd != nullptr) {
      nlohmann::json jsCmd;

      jsCmd["id"] = cmdIdx;
      jsCmd["access"] = "read";
      jsCmd["desc"] = "读命令" + std::to_string(cmdIdx);

      nlohmann::json jsSpot = nlohmann::json::array();

      for (auto spot : cmd->spots_) {
        jsSpot.push_back(spot->name);
      }

      jsCmd["spots"] = jsSpot;
      jsCmdList.push_back(jsCmd);
    }
    cmdIdx++;
  }

  for (auto iCmd : write_commands_) {
    auto cmd = std::dynamic_pointer_cast<Command>(iCmd);
    if (cmd != nullptr) {
      nlohmann::json jsCmd;

      jsCmd["id"] = cmdIdx;
      jsCmd["access"] = "write";
      jsCmd["desc"] = "写命令" + std::to_string(cmdIdx);

      nlohmann::json jsSpot = nlohmann::json::array();

      for (auto spot : cmd->spots_) {
        jsSpot.push_back(spot->name);
      }

      jsCmd["spots"] = jsSpot;
      jsCmdList.push_back(jsCmd);
    }
    cmdIdx++;
  }

  nlohmann::json jsData;

  if (board_info_->resource_id.find("d") != std::string::npos) {
    jsData["board_type"] = this->board_info_->board_type;
    jsData["commands"] = jsCmdList;
    jsData["debug_id"] = board_info_->resource_id;
  } else {
    jsData["commands"] = jsCmdList;
  }
  nlohmann::json js;
  js["error_code"] = "00";
  js["error_msg"] = "success";
  js["data"] = jsData;
  param = js.dump();
  return 0;
}
void Board::SetRange(const std::string& params, std::string& result) {
  std::string limit_path = "/xbrother/data/limit/" + this->board_info_->resource_id + ".json";
  bool is_exist = false;
  std::string lower_limit;
  std::string upper_limit;
  std::string spot_id;
  nlohmann::json resp;
  float lower, upper;
  try {
    auto js = nlohmann::json::parse(params);
    lower = js["lower_limit"];
    upper = js["upper_limit"];
    spot_id = js["spot_id"];

  } catch (const std::exception& e) {
    resp["error_code"] = "-99";
    resp["error_msg"] = "json parse failed!";
    Error("json parse failed! {}", params);
    return;
  }

  if (access(limit_path.c_str(), F_OK) == 0) {
    is_exist = true;
  } else {
    std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
    limit_path = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/limit/" + this->board_info_->resource_id + ".json";
    if (access(limit_path.c_str(), F_OK) == 0) is_exist = true;
  }

  for (auto& spot : this->spotByIdx_) {
    if (spot.second->resource_id == spot_id) {
      if (is_exist) {
        try {
          nlohmann::json js;
          std::ifstream(limit_path) >> js;
          js[spot_id]["upperlimit"] = upper;
          js[spot_id]["lowerlimit"] = lower;
          std::ofstream(limit_path) << std::setw(4) << js;
        } catch (const std::exception& e) {
          Error("write to limit file failed! path:{} ", limit_path);
        }
      }

      auto Vspot = std::dynamic_pointer_cast<virtual_spot>(spot.second);
      Vspot->lower = lower;
      Vspot->upper = upper;
    }
  }

  resp["error_code"] = "00";
  resp["error_msg"] = "success";
  result = resp.dump();
}
void Board::GetRange(std::string& result) {
  nlohmann::json resp;
  nlohmann::json data = nlohmann::json::array();
  std::map<int, std::shared_ptr<Spot>> spotByIdx_sorted;
  for (const auto& spot : this->spotByIdx_) {
    spotByIdx_sorted.emplace(spot);
  }

  for (auto& spot : spotByIdx_sorted) {
    nlohmann::json sp;
    auto Vspot = std::dynamic_pointer_cast<virtual_spot>(spot.second);
    bool resEnable = true;
    sp["enable"] = resEnable;
    sp["spot_id"] = Vspot->resource_id;
    sp["lower_limit"] = Vspot->lower;
    sp["upper_limit"] = Vspot->upper;
    sp["spot_name"] = Vspot->name;
    if (Vspot->value_type == XbrotherValueType::VInt) {
      sp["value_type"] = "int";
    } else if (Vspot->value_type == XbrotherValueType::VFloat) {
      sp["value_type"] = "float";
    } else {
      sp["value_type"] = "string";
    }
    data.push_back(sp);
  }
  resp["data"] = data;
  resp["error_code"] = "00";
  resp["error_msg"] = "success";
  result = resp.dump();
}
void Board::ResetRange(const std::string& params, std::string& result) {
  std::string resource_id;
  std::string limit_path = "/xbrother/data/limit/" + this->board_info_->resource_id + ".json";
  bool is_exist = false;
  nlohmann::json resp;
  try {
    auto js = nlohmann::json::parse(params);
    resource_id = js["spot_id"];
  } catch (const std::exception& e) {
    resp["error_code"] = "-99";
    resp["error_msg"] = "json parse failed!";
    Error("json parse failed! {}", params);
    return;
  }
  if (access(limit_path.c_str(), F_OK) == 0) {
    is_exist = true;
  } else {
    std::string  rootfsPath = xbrother::EnvVar::GetInstance()->GetEnvString("RT_ROOT_PATH");
    limit_path = rootfsPath + "/opt/data/glusterfsdata/mount/xtemplate.v2/limit/" + this->board_info_->resource_id + ".json";
    if (access(limit_path.c_str(), F_OK) == 0) is_exist = true;
  }

  for (auto& spot : this->spotByIdx_) {
    if (spot.second->resource_id == resource_id) {
      if (is_exist) {
        try {
          nlohmann::json js;
          std::ifstream(limit_path) >> js;
          js[resource_id]["lowerlimit"] = 0.000000;
          js[resource_id]["upperlimit"] = 100.000000;
          std::ofstream(limit_path) << std::setw(4) << js;
        } catch (const std::exception& e) {
          Error("write to limit file failed! path:{} ", limit_path);
        }
      }

      auto Vspot = std::dynamic_pointer_cast<virtual_spot>(spot.second);
      Vspot->lower = 0.000000;
      Vspot->upper = 100.000000;
    }
  }

  resp["error_code"] = "00";
  resp["error_msg"] = "success";
  result = resp.dump();
}
void Board::SetStatu(const std::string& params, std::string& result) {
  int status;
  nlohmann::json resp;
  try {
    auto js = nlohmann::json::parse(params);
    status = js["status"];
  } catch (const std::exception& e) {
    resp["error_code"] = "-99";
    resp["error_msg"] = "json parse failed!";
    Error("json parse failed! {}", params);
    return;
  }

  if (virtual_enable && status_.Value() != XbrotherStatus::StopCollect) {
    if (status == 0) {
      this->status_.virDevInterrupt();
    } else {
      this->status_.virDevNormal();
    }
  }

  resp["error_code"] = "00";
  resp["error_msg"] = "success";
  result = resp.dump();
}
