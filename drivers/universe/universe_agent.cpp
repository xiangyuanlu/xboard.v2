#include "universe_agent.h"

#include <absl/strings/str_split.h>
#include <config/collect_config.h>

#include <algorithm>

#include "log/log.h"
#include "universe_command_executor.h"
#include "util/util.h"
UniverseAgent::UniverseAgent(BoardInfo &info) : AbstractAgent(info) {
  std::string luaFile, protocolPath;

  CollectConfig::Instance().ConfigGet("alp_protocol_path", protocolPath);
  luaFile = protocolPath + "/" + info.protocol + "/main.gen.lua";
  if (access(luaFile.c_str(), F_OK) != 0) {
    CollectConfig::Instance().ConfigGet("protocol_path", protocolPath);
    //兼容初版定制驱动protocol字段带“.lua”后缀
    if (info.protocol.find(".lua") != std::string::npos)
      luaFile = protocolPath + "/" + info.protocol;
    else
      luaFile = protocolPath + "/" + info.protocol + ".lua";
  }

  executor_ = std::make_shared<UniverseCommandExecutor>(luaFile);
}

UniverseAgent::~UniverseAgent() {}

int UniverseAgent::AdjustThreadNum(const std::shared_ptr<Board>& board,
                                   int thread_num) const {
  // UDP主动上报由共享监听线程统一收包，每个设备Agent只保留一个Lua处理线程。
  if (board->board_info_->transfer_param.find(
          "transfer=LuaUdpServerTransfer") != std::string::npos) {
    return 1;
  }
  return thread_num;
}

void UniverseAgent::RemoveConcurrency(std::shared_ptr<Board> board) {
  if (board->board_info_->transfer_param.find(
          "transfer=LuaUdpServerTransfer") == std::string::npos) {
    AbstractAgent::RemoveConcurrency(board);
    return;
  }

  auto thread = std::find(thread_num_.begin(), thread_num_.end(), 1);
  if (thread != thread_num_.end()) {
    thread_num_.erase(thread);
  }
  if (thread_num_.empty()) {
    threadNum_ = 1;
    return;
  }

  auto max_thread = std::max_element(thread_num_.begin(), thread_num_.end());
  if (max_thread != thread_num_.end()) {
    threadNum_ = *max_thread;
  }
}

int UniverseAgent::Match(std::string params) {
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));

  auto transfer = paramKV["transfer"];

  if (transfer == "ComTransfer") {
    if (paramKV["com"] != params_["com"]) {
      return -1;
    }

  } else if ((transfer == "TcpTransfer") || (transfer == "UdpTransfer")) {
    if (paramKV["ip"] != params_["ip"] || (paramKV["port"] != params_["port"])) {
      return -1;
    }
  } else if (transfer == "TcpServerTransfer") {
    if (paramKV["port"] != params_["port"])
      return -1;
  } else if (transfer == "LuaUdpServerTransfer") {
    if (paramKV["port"] != params_["port"] ||
        paramKV["source_ip"] != params_["source_ip"] ||
        paramKV["source_port"] != params_["source_port"]) {
      return -1;
    }
  }

  return 0;
}
