#include "universe_agent.h"

#include <absl/strings/str_split.h>
#include <config/collect_config.h>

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
  } else if (transfer == "TcpServerTransfer" || transfer == "UdpServerTransfer") {
    if (paramKV["port"] != params_["port"])
      return -1;
  }

  return 0;
}
