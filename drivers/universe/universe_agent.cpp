#include "universe_agent.h"

#include "universe_command_executor.h"
#include "util/util.h"

UniverseAgent::UniverseAgent(BoardInfo &info) : AbstractAgent(info.transfer_param) {
  std::string luaFile = "/home/xbrother/app/xtemplate/protocol/" + info.protocol + ".lua";
  executor_ = std::make_shared<UniverseCommandExecutor>(luaFile);
}

UniverseAgent::~UniverseAgent() {}
